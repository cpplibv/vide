#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/smart_ptr_protocol.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_traits.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>


namespace vide::detail { // ------------------------------------------------------------------------

template <class Pointer>
consteval std::string_view smart_ptr_array_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize [" + diagnostic_name<Pointer>() + "]: the pointer does not know the length of its array.\n"
			"    Use std::vector or a smart pointer to std::array instead.\n");
}

/// A pointer of another kind: its serializer is in header, not included
template <class Pointer>
consteval std::string_view missing_kind_message(std::string_view kind, std::string_view header) {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize [" + diagnostic_name<Pointer>() + "]: [" + diagnostic_name<smart_ptr_element_t<Pointer>>() + "] is " +
			std::string(kind) + ",\n"
			"    its pointers serialize through " + std::string(header) + ". Include it where the pointer is serialized.\n");
}

template <class T, class D>
consteval std::string_view custom_deleter_load_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot load [" + diagnostic_name<std::unique_ptr<T, D>>() + "]: it creates the object with new, which only\n"
			"    std::default_delete releases. Specialize vide::serializer for this pointer to load it through its own allocation.\n");
}

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

template <class T>
struct smart_ptr_traits<std::shared_ptr<T>> {
	using element_type = T;
	using stored_type = std::shared_ptr<void>;

	/// One allocation for the object and its control block
	static std::shared_ptr<void> make(const ObjectRecipe& recipe) {
		return recipe.makeShared();
	}

	static std::shared_ptr<T> share(const std::shared_ptr<void>& stored, T* element) {
		return std::shared_ptr<T>(stored, element); // Aliasing constructor
	}
};

template <class T, class D>
struct smart_ptr_traits<std::unique_ptr<T, D>> {
	using element_type = T;
	static constexpr bool shared = false;

	static std::unique_ptr<T, D> adopt(T* element) {
		// Only std::default_delete matches the new of a loaded object
		if constexpr (!std::is_same_v<D, std::default_delete<T>>)
			static_assert(false, detail::custom_deleter_load_message<T, D>());
		return std::unique_ptr<T, D>(element);
	}
};

// -------------------------------------------------------------------------------------------------

/// Every smart pointer smart_ptr_traits describes, the object stored as its static type. Pointers to polymorphic types
/// take vide/type/polymorphic.hpp or vide/type/sealed.hpp, whose serializers are more constrained
template <class Pointer>
		requires detail::smart_ptr<Pointer>
struct serializer<Pointer> {
	using Protocol = detail::smart_ptr_protocol<Pointer>;
	friend Protocol;

	template <class Archive>
	static void serialize(Archive& ar, Pointer& var, std::uint32_t) {
		// Reaching here with a pointer of another kind, its header is missing
		if constexpr (std::is_array_v<typename Protocol::element_type>)
			static_assert(false, detail::smart_ptr_array_message<Pointer>());
		else if constexpr (detail::sealed_smart_ptr<Pointer>)
			static_assert(false, detail::missing_kind_message<Pointer>("in a sealed hierarchy", "vide/type/sealed.hpp"));
		else if constexpr (detail::polymorphic_smart_ptr<Pointer>)
			static_assert(false, detail::missing_kind_message<Pointer>("polymorphic", "vide/type/polymorphic.hpp"));
		else if constexpr (!Protocol::described)
			static_assert(false, detail::undescribed_smart_ptr_message<Pointer>());
		else if constexpr (Archive::is_output)
			Protocol::template save<serializer>(ar, var);
		else
			Protocol::template load<serializer>(ar, var);
	}

private:
	template <class Archive>
	static void saveObject(Archive& ar, const Pointer& var, const void*) {
		ar.nvp("data", *var);
	}

	template <class Archive>
	static void loadObject(Archive& ar, Pointer& var, detail::PendingObject pending) {
		Protocol::template loadNew<typename Protocol::value_type>(ar, var, pending);
	}
};

// -------------------------------------------------------------------------------------------------

/// Stored as the std::shared_ptr it points to, for both polymorphic and non-polymorphic types
template <class T>
struct serializer<std::weak_ptr<T>> {
	static constexpr bool minimal = true;

	template <class Archive>
	static void serialize(Archive& ar, std::weak_ptr<T>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar(var.lock());

		} else { // Archive::is_input ---
			std::shared_ptr<T> value;
			ar(value);
			var = std::move(value);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
