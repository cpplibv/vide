#pragma once

#include <vide/access.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/details/object_recipe.hpp>
#include <vide/details/polymorphic_cast.hpp>
#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/sealed_hierarchy.hpp>
#include <vide/details/stored_smart_ptr.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/smart_ptr_traits.hpp>
#include <vide/traits/underlying_archive.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>


// Every smart pointer serializer is built on smart_ptr_protocol: vide/type/memory.hpp, vide/type/polymorphic.hpp
// and vide/type/sealed.hpp only differ in what tells the type of a new object, nothing for plain pointers. The head
// before it, and owning, sharing and constructing the object are the same for all three:
//
//     shared:      ref, type, data     ref 0 is null; type and data at the first occurrence of a ref only
//     not shared:  valid, type, data   type and data only when valid
//                  type, data          NullMarker::type_id: type 0 is null, no data follows
//
// The serializers share the refs of an archive: a pointer of one kind can reference an object loaded by another

namespace vide::detail { // ------------------------------------------------------------------------

/// A pointer smart_ptr_traits describes
template <class Pointer>
concept smart_ptr = requires { typename smart_ptr_traits<Pointer>::element_type; };

template <class Pointer>
using smart_ptr_element_t = typename smart_ptr_traits<Pointer>::element_type;

/// Smart pointer into a sealed hierarchy, polymorphic or not: only its serializer tells what is wrong with it
template <class Pointer>
concept sealed_smart_ptr =
		smart_ptr<Pointer> &&
		in_sealed_hierarchy<smart_ptr_element_t<Pointer>>;

/// Smart pointer to a polymorphic type outside sealed hierarchies
template <class Pointer>
concept polymorphic_smart_ptr =
		smart_ptr<Pointer> &&
		std::is_polymorphic_v<smart_ptr_element_t<Pointer>> &&
		!in_sealed_hierarchy<smart_ptr_element_t<Pointer>>;

// -------------------------------------------------------------------------------------------------

/// Traits of a pointer owning an object made by new
template <class Traits>
concept adopting_traits = requires (typename Traits::element_type* element) {
	{ Traits::shared } -> std::convertible_to<bool>;
	Traits::adopt(element);
};

/// Traits of a shared pointer with an owner of its own
template <class Traits>
concept making_traits = requires (const ObjectRecipe& recipe, const typename Traits::stored_type& stored, typename Traits::element_type* element) {
	{ Traits::make(recipe) } -> std::same_as<typename Traits::stored_type>;
	Traits::share(stored, element);
};

template <class Pointer>
consteval std::string_view undescribed_smart_ptr_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize [" + diagnostic_name<Pointer>() + "]: its vide::smart_ptr_traits must describe one way of owning an object:\n"
			"    shared and adopt(), or stored_type, make() and share().\n");
}

// -------------------------------------------------------------------------------------------------

/// Restores a pointer to a base of a T loaded earlier; nullptr for a type without polymorphic bases to restore
template <class T>
constexpr inline UpcastFn upcast_fn = [] -> UpcastFn {
	if constexpr (std::is_polymorphic_v<T>)
		return &polymorphicUpcast<T>;
	else
		return nullptr;
}();

// -------------------------------------------------------------------------------------------------

/// The template of a pointer, or the pointer itself if it is not a template specialization
consteval std::meta::info smart_ptr_template(std::meta::info pointer) {
	pointer = dealias(pointer);
	return has_template_arguments(pointer) ? template_of(pointer) : pointer;
}

/// Qualified name of a pointer template: "std::shared_ptr". display_string_of would spell out its whole declaration
consteval std::string smart_ptr_template_name(std::meta::info pointerTemplate) {
	std::string name(identifier_of(pointerTemplate));
	for (std::meta::info scope = parent_of(pointerTemplate); scope != ^^::; scope = parent_of(scope)) {
		if (is_type(scope)) // A class, possibly a specialization: its display string is qualified already
			return std::string(display_string_of(scope)) + "::" + name;
		if (!has_identifier(scope)) // Unnamed namespace
			break;
		name = std::string(identifier_of(scope)) + "::" + name;
	}
	return name;
}

template <std::meta::info Template>
constexpr inline SmartPtrFamily smart_ptr_family{std::define_static_string(smart_ptr_template_name(Template))};

/// The loadingType subobject of the object loaded earlier under ref. Throws unless it was loaded through a pointer of
/// family and is, or converts to, a loadingType
// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
VIDE_NOINLINE void* loadedElement(const StoredInputPointer& stored, std::uint32_t ref, const util::ObjectType& loadingType, const SmartPtrFamily& family) {
	if (stored.family != &family)
		throw Exception(
				"Type mismatch. Pointer type '" + std::string(family.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as a different '" +
				std::string(stored.family->name) + "' pointer type.");

	if (stored.objectType == loadingType)
		return stored.object;

	// A non-polymorphic object converts to no other type
	if (stored.upcast == nullptr)
		throw Exception(
				"Type mismatch. '" + std::string(family.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as type '" +
				std::string(stored.objectType.name) + "', now it is requested as type '" + std::string(loadingType.name) + "'.");

	return stored.upcast(stored.object, *loadingType.info);
}

/// How a pointer that is not shared stores null; a shared one stores ref 0 either way
enum class NullMarker {
	/// A "valid" flag of its own
	valid_flag,
	/// Id 0 of the type the serializer writes next; the head itself is empty then
	type_id,
};

/// What loadHead read: whether a new object follows
struct PendingObject {
	bool follows = false;
	/// The slot of the new object's ref; nullptr for a pointer that is not shared
	StoredInputPointer* stored = nullptr;

	explicit operator bool() const {
		return follows;
	}
};

// -------------------------------------------------------------------------------------------------

/// Everything vide does with a smart pointer, built on what its smart_ptr_traits describes; the pointer serializers
/// only add what tells the type of a new object
template <class Pointer>
struct smart_ptr_protocol {
	using traits = smart_ptr_traits<Pointer>;
	using element_type = typename traits::element_type;
	using value_type = std::remove_const_t<element_type>;

	static constexpr bool makes = making_traits<traits>;
	static constexpr bool adopts = adopting_traits<traits>;
	/// Exactly one way of owning an object; nothing below compiles otherwise
	static constexpr bool described = makes != adopts;
	static constexpr bool shared = [] {
		if constexpr (adopts)
			return static_cast<bool>(traits::shared);
		else
			return makes;
	}();

private:
	static const SmartPtrFamily& family() {
		return smart_ptr_family<smart_ptr_template(^^Pointer)>;
	}

	/// The whole object: reached from a pointer to any of its bases, virtual ones too
	static const void* objectOf(const Pointer& var) {
		const element_type* element = std::addressof(*var);
		if constexpr (std::is_polymorphic_v<element_type>)
			return dynamic_cast<const void*>(element);
		else
			return element;
	}

	/// The new object of what make() returned
	// A template only because stored_type exists only in traits that make
	template <class Stored>
	static void* madeObject(const Stored& made) {
		return const_cast<void*>(static_cast<const void*>(made.get()));
	}

	/// Keeps the owner of a new shared object in the slot of its ref, where later refs and cycles back to it find it
	template <class Owner>
	static void keep([[maybe_unused]] PendingObject pending, [[maybe_unused]] Owner&& owner, [[maybe_unused]] const util::ObjectType& objectType,
			[[maybe_unused]] UpcastFn upcast, [[maybe_unused]] void* object) {
		if constexpr (shared)
			pending.stored->assign(std::forward<Owner>(owner), objectType, family(), upcast, object);
	}

	/// Pointer to the object loaded earlier under ref
	static Pointer shareLoaded(const StoredInputPointer& stored, std::uint32_t ref) {
		auto* element = static_cast<element_type*>(
				loadedElement(stored, ref, util::object_type<value_type>, family()));

		if constexpr (makes)
			return traits::share(stored.get<typename traits::stored_type>(), element);
		else
			return traits::adopt(element);
	}

public:
	/// Writes the ref of a shared pointer, the null marker of any other. The whole object when its type and data
	/// follow; nullptr when the pointer is null or an earlier ref saved the object
	template <NullMarker Marker = NullMarker::valid_flag, class Archive>
	static const void* saveHead(Archive& ar, const Pointer& var) {
		if constexpr (shared) {
			if (!var) {
				ar.nvp("ref", std::uint32_t{0});
				return nullptr;
			}

			const void* object = objectOf(var);
			const auto [stored, ref, new_] = ar.registerSmartPointer(object);
			ar.nvp("ref", ref);
			if (!new_)
				return nullptr;

			stored.assign(var); // Holds the object until the archive ends: no later object can take its address
			return object;
		} else {
			const bool valid = static_cast<bool>(var);
			if constexpr (Marker == NullMarker::valid_flag)
				ar.nvp("valid", valid);
			return valid ? objectOf(var) : nullptr;
		}
	}

	/// Reads what saveHead wrote. Null and an object loaded under an earlier ref go to var; otherwise a new object
	/// follows, for loadNew or loadRegistered. With NullMarker::type_id a pointer that is not shared always follows,
	/// its type tells null
	template <NullMarker Marker = NullMarker::valid_flag, class Archive>
	static PendingObject loadHead(Archive& ar, Pointer& var) {
		if constexpr (shared) {
			std::uint32_t ref;
			ar.nvp("ref", ref);
			if (ref == 0) {
				var = Pointer();
				return {};
			}

			const auto [stored, new_] = ar.registerSmartPointer(ref);
			if (!new_) {
				var = shareLoaded(stored, ref);
				return {};
			}
			return {true, &stored};
		} else if constexpr (Marker == NullMarker::valid_flag) {
			bool valid;
			ar.nvp("valid", valid);
			if (!valid)
				var = Pointer();
			return {valid, nullptr};
		} else {
			return {true, nullptr};
		}
	}

	/// Loads a new E, value_type or a class below it, into var. A shared one is kept before its data loads, so a
	/// cycle back to it finds it; var gets it only after, so a throwing load keeps the previous value
	// Nothing returns the owner on purpose: a std::unique_ptr return costs measurable -O3 compile time
	template <class E, class Archive>
	static void loadNew(Archive& ar, Pointer& var, PendingObject pending) {
		E* object;
		Pointer owner;
		if constexpr (makes) {
			typename traits::stored_type made = traits::make(object_recipe<E>);
			object = static_cast<E*>(madeObject(made));
			owner = traits::share(made, object);
			keep(pending, std::move(made), util::object_type<E>, upcast_fn<E>, object);
		} else {
			object = access::construct<E>();
			owner = traits::adopt(object); // adopt owns it even when it throws
			keep(pending, owner, util::object_type<E>, upcast_fn<E>, object);
		}

		ar.nvp("data", *object);
		var = std::move(owner);
	}

	/// Loads a new object of a registered type into var, as loadNew
	template <class Archive>
	static void loadRegistered(Archive& ar, Pointer& var, PendingObject pending, const polymorphic_detail::InputSerializers& serializers) {
		void* object;
		Pointer owner;
		if constexpr (makes) {
			typename traits::stored_type made = traits::make(*serializers.recipe);
			object = madeObject(made);
			owner = traits::share(made, static_cast<element_type*>(serializers.upcast(object, typeid(element_type))));
			keep(pending, std::move(made), serializers.objectType, serializers.upcast, object);
		} else {
			const auto constructed = serializers.construct(typeid(element_type));
			object = constructed.object;
			owner = traits::adopt(static_cast<element_type*>(constructed.element)); // adopt owns it even when it throws
			keep(pending, owner, serializers.objectType, serializers.upcast, object);
		}

		serializers.load(&to_underlying_ar(ar), object);
		var = std::move(owner);
	}
};

} // namespace vide::detail ------------------------------------------------------------------------
