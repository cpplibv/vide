//

#pragma once

#include <vide/access.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_tag.hpp>

#include <cstdint>
#include <memory>
#include <string_view>
#include <type_traits>


namespace vide::detail { // ------------------------------------------------------------------------

template <class T, class D>
consteval std::string_view custom_deleter_load_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot load [" + diagnostic_name<std::unique_ptr<T, D>>() + "]: it creates the object with new, which only\n"
			"    std::default_delete releases. Specialize vide::serializer for this pointer to load it through its own allocation.\n");
}

/// The only deleter matching the new of a loaded object
template <class T, class D>
inline constexpr bool loadable_deleter = std::is_same_v<D, std::default_delete<T>>;

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

constexpr inline SmartPtrTag type_tag_std_shared_ptr{"std::shared_ptr"};

template <class T>
		requires (!std::is_polymorphic_v<T>)
struct serializer<std::shared_ptr<T>> {
	template <class Archive>
	static void serialize(Archive& ar, std::shared_ptr<T>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			if (!var) {
				ar.nvp("ref", std::uint32_t{0});
				return;
			}

			const auto* objectAddress = var.get();
			const auto [stored, ref, new_] = ar.registerSmartPointer(objectAddress);
			ar.nvp("ref", ref);
			if (new_) {
				stored.assign(var);
				ar.nvp("data", *objectAddress);
			}
		} else {
			std::uint32_t ref;
			ar.nvp("ref", ref);
			if (ref == 0) {
				var = nullptr;
				return;
			}

			const auto [stored, new_] = ar.registerSmartPointer(ref);
			if (new_) {
				using NonConstT = std::remove_const_t<T>;
				// TODO P2: switch to make_shared_for_overwrite
				//		auto realPtr = std::make_shared<Storage<NonConstT>>();
				//		::vide::access::construct<T>(realPtr.get());
				//		auto ptr = std::shared_ptr<NonConstT>(realPtr, reinterpret_cast<NonConstT>(realPtr.get().data));
				std::shared_ptr<NonConstT> ptr(::vide::access::construct<NonConstT>());
				NonConstT* objectAddress = ptr.get();
				stored.assign(ptr, util::object_type<T>, &type_tag_std_shared_ptr);
				var = std::move(ptr);
				ar.nvp("data", *objectAddress);
				return;
			}

			if (stored.pointerType != &type_tag_std_shared_ptr)
				throw Exception(
						"Type mismatch. Non-polymorphic pointer type '" + std::string(type_tag_std_shared_ptr.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as a different '" +
						std::string(stored.pointerType->name) + "' pointer type.");

			if (stored.objectType != util::object_type<T>) // This check also handles any polymorphic mismatch
				throw Exception(
						"Type mismatch. Non-polymorphic '" + std::string(type_tag_std_shared_ptr.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as type '" +
						std::string(stored.objectType.name) + "' is now requested as type '" + std::string(util::type_name<T>) + "'.");

			stored.copyTo(&var);
		}
	}
};

// -------------------------------------------------------------------------------------------------

template <class T, class D>
		requires (!std::is_polymorphic_v<T>)
struct serializer<std::unique_ptr<T, D>> {
	template <class Archive>
	static void serialize(Archive& ar, std::unique_ptr<T, D>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			// unique_ptr gets one bool of metadata which signifies whether they were a nullptr
			ar.nvp("valid", var != nullptr);
			if (var == nullptr)
				return;

			ar.nvp("data", *var);
		} else if constexpr (!detail::loadable_deleter<T, D>) {
			static_assert(false, detail::custom_deleter_load_message<T, D>());
		} else {
			bool valid;
			ar.nvp("valid", valid);

			if (!valid) {
				var = nullptr;
				return;
			}

			using NonConstT = std::remove_const_t<T>;
			std::unique_ptr<NonConstT, D> ptr(::vide::access::construct<NonConstT>());
			ar.nvp("data", *ptr);
			var = std::move(ptr);
		}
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
		} else {
			std::shared_ptr<T> value;
			ar(value);
			var = std::move(value);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
