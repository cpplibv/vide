//

#pragma once

#include <vide/access.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/polymorphic_impl.hpp>
#include <vide/details/stored_smart_ptr.hpp>
#include <vide/details/traits.hpp>
#include <vide/details/util.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_tag.hpp>
#include <vide/smart_ptr_traits.hpp>
#include <vide/types/memory.hpp>
#include <vide/types/std_string.hpp>
#include <vide/traits/underlying_archive.hpp>

#include <cassert>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <typeindex>
#include <typeinfo>
#include <utility>


/// Registers a polymorphic type, so pointers to its bases save and load it. Stored under its qualified name:
/// VIDE_REGISTER_TYPE(shapes::Circle) -> "shapes::Circle". Binds to the archives registered so far (include them
/// first); registering again in another translation unit adds the archives included there
#define VIDE_REGISTER_TYPE(...) \
	static_assert(::vide::detail::registerType<__VA_ARGS__>(typename [: ::vide::detail::registered_archives() :]{}));

/// Registers a polymorphic type under a name of its own: for template specializations, or to keep a name stable
/// across renames. VIDE_REGISTER_TYPE_WITH_NAME("circle", shapes::Circle)
#define VIDE_REGISTER_TYPE_WITH_NAME(Name, ...) \
	namespace vide::detail { \
	template <> \
	constexpr inline const char* polymorphic_name<__VA_ARGS__> = Name; \
	} /* namespace vide::detail */ \
	VIDE_REGISTER_TYPE(__VA_ARGS__)

//! Adds a way to force initialization of a translation unit containing
//! calls to VIDE_REGISTER_TYPE
/*! In C++, dynamic initialization of non-local variables of a translation
    unit may be deferred until "the first odr-use of any function or variable
    defined in the same translation unit as the variable to be initialized."

    Informally, odr-use means that your program takes the address of or binds
    a reference directly to an object, which must have a definition.

    Since polymorphic type support in vide relies on the dynamic
    initialization of certain global objects happening before
    serialization is performed, it is important to ensure that something
    from files that call VIDE_REGISTER_TYPE is odr-used before serialization
    occurs, otherwise the registration will never take place.  This may often
    be the case when serialization is built as a shared library external from
    your main program.

    This macro, with any name of your choosing, should be placed into the
    source file that contains calls to VIDE_REGISTER_TYPE.

    Its counterpart, VIDE_FORCE_DYNAMIC_INIT, should be placed in its
    associated header file such that it is included in the translation units
    (source files) in which you want the registration to appear.

    @relates VIDE_FORCE_DYNAMIC_INIT
    */
#define VIDE_REGISTER_DYNAMIC_INIT(LibName)                \
	namespace vide::detail {                               \
	void VIDE_DLL_EXPORT dynamic_init_dummy_##LibName() {} \
	} /* namespace vide::detail */

//! Forces dynamic initialization of polymorphic support in a
//! previously registered source file
/*! @sa VIDE_REGISTER_DYNAMIC_INIT

    See VIDE_REGISTER_DYNAMIC_INIT for detailed explanation
    of how this macro should be used.  The name used should
    match that for VIDE_REGISTER_DYNAMIC_INIT. */
#define VIDE_FORCE_DYNAMIC_INIT(LibName)                    \
	namespace vide::detail {                                \
	void VIDE_DLL_EXPORT dynamic_init_dummy_##LibName();    \
	} /* namespace vide::detail */                          \
	namespace {                                             \
	struct dynamic_init_##LibName {                         \
		dynamic_init_##LibName() {                          \
			::vide::detail::dynamic_init_dummy_##LibName(); \
		}                                                   \
	} dynamic_init_instance_##LibName;                      \
	} /* namespace */


namespace vide::polymorphic_detail { // ------------------------------------------------------------

/// Throws for a type not registered with VIDE_REGISTER_TYPE for the archive
// Template and VIDE_NOINLINE solely for compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwUnregisteredPolymorphicType(const char* loadSave, const std::string& typeName, std::string_view archiveName) {
	throw vide::Exception(std::string("Trying to ") + loadSave + " an unregistered polymorphic type: " + typeName + " with " + std::string(archiveName) + ".\n"
			"Make sure your type is registered with VIDE_REGISTER_TYPE and that the archive "
			"you are using was included (and registered with VIDE_REGISTER_ARCHIVE) prior to calling VIDE_REGISTER_TYPE.\n"
			"If your type is already registered and you still see this error, you may need to use VIDE_REGISTER_DYNAMIC_INIT.");
}

/// Input binding registered under polymorphic_name for archive
// Template and VIDE_NOINLINE solely for compile time
template <class = void>
VIDE_NOINLINE InputSerializers getPolymorphicInputSerializer(std::type_index archive, std::string_view archiveName, const std::string& polymorphic_name) {
	const auto& inputs = detail::PolymorphicRegistry::instance().inputs;
	const auto it = inputs.find({archive, polymorphic_name});
	if (it == inputs.end())
		throwUnregisteredPolymorphicType("load", polymorphic_name, archiveName);
	detail::PolymorphicRegistry::checkUniqueName(polymorphic_name);
	return it->second;
}

/// Input binding registered under polymorphic_name for the archive of ar
template <class Archive>
inline InputSerializers getPolymorphicInputSerializer(Archive&, const std::string& polymorphic_name) {
	using Underlying = underlying_archive_t<Archive>;
	return getPolymorphicInputSerializer(typeid(Underlying), util::type_name<Underlying>, polymorphic_name);
}

/// Output binding registered for objectType with archive
// Template and VIDE_NOINLINE solely for compile time
template <class = void>
VIDE_NOINLINE const OutputSerializers& getPolymorphicOutputSerializers(
		std::type_index archive, std::string_view archiveName, const std::type_info& objectType, bool isAbstract) {
	const auto& outputs = detail::PolymorphicRegistry::instance().outputs;
	const auto it = outputs.find({archive, std::type_index(objectType)});
	if (it == outputs.end())
		throwUnregisteredPolymorphicType(isAbstract ? "save [polymorphic abstract]" : "save [polymorphic not abstract]", util::demangle(objectType.name()), archiveName);
	return it->second;
}

// Template and VIDE_NOINLINE solely for compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwNotDefaultConstructible(std::string_view typeName) {
	throw Exception("Cannot load a polymorphic type '" + std::string(typeName) + "' that is not default constructable");
}

/// Serializers of the type behind polymorphic_id; its name is read at the id's first occurrence
template <class Archive>
InputSerializers loadPolymorphicSerializers(Archive& ar, polymorphic_id_t polymorphic_id) {
	auto [serializer, newType] = ar.registerPolymorphicType(polymorphic_id);
	if (newType) {
		std::string polymorphic_name;
		ar.nvp("polymorphic_name", polymorphic_name);
		serializer = getPolymorphicInputSerializer(ar, polymorphic_name);
	}
	return serializer;
}

/// The loadingType subobject of the object loaded earlier under ref through the pointer family tag
// Template and VIDE_NOINLINE solely for compile time
template <class = void>
VIDE_NOINLINE void* getLoadedElement(const detail::StoredInputPointer& stored, std::uint32_t ref, const util::ObjectType& loadingType, const SmartPtrTag& tag) {
	if (stored.pointerType != &tag)
		throw Exception(
				"Type mismatch. Polymorphic pointer type '" + std::string(tag.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as a different '" +
				std::string(stored.pointerType->name) + "' pointer type.");

	if (stored.objectType == loadingType)
		return stored.object;

	if (stored.upcast == nullptr)
		throw Exception(
				"Type mismatch. Polymorphic '" + std::string(tag.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as non-polymorphic type '" +
				std::string(stored.objectType.name) + "', but now it is requested as polymorphic type '" + std::string(loadingType.name) + "'.");

	return stored.upcast(stored.object, *loadingType.info);
}

/// Shared pointers with a control block outside the object, see smart_ptr_traits
template <class Traits>
concept makes_owner = Traits::shared && requires {
	typename Traits::stored_type;
	Traits::make();
};

template <class Pointer>
concept polymorphic_smart_ptr = requires { typename smart_ptr_traits<Pointer>::element_type; } &&
		std::is_polymorphic_v<typename smart_ptr_traits<Pointer>::element_type>;

template <class Pointer>
consteval std::string_view unmade_smart_ptr_message() {
	return detail::diagnostic_message(
			"    ERROR: Vide cannot load polymorphic objects into [" + detail::diagnostic_name<Pointer>() + "]: the registry makes only\n"
			"    std::shared_ptr owners. Give its vide::smart_ptr_traits adopt() instead of make().\n");
}

/// Writes the ref of object for shared pointers; false when an earlier ref saved the object already
template <class Traits, class Archive, class Pointer>
bool registerSavedPointer(Archive& ar, const Pointer& var, const void* object) {
	if constexpr (Traits::shared) {
		const auto [stored, ref, new_] = ar.registerSmartPointer(object);
		ar.nvp("ref", ref);
		if (new_)
			stored.assign(var);
		return new_;
	} else {
		return true;
	}
}

template <class Traits, class Archive, class Pointer>
void savePolymorphicPointer(Archive& ar, const Pointer& var) {
	using T = typename Traits::element_type;

	if constexpr (Traits::shared) {
		if (!var) {
			ar.nvp("ref", std::uint32_t{0});
			return;
		}
	} else {
		// One bool of metadata: whether the pointer is null
		ar.nvp("valid", static_cast<bool>(var));
		if (!var)
			return;
	}

	const std::type_info& objectType = typeid(*var);

	// An abstract T is never the dynamic type
	if constexpr (!std::is_abstract_v<T>) {
		if (objectType == typeid(T)) {
			// The static type is the dynamic type: no casts, no registered type, polymorphic_id 0
			if (registerSavedPointer<Traits>(ar, var, var.get())) {
				ar.nvp("polymorphic_id", polymorphic_id_t{0});
				ar.nvp("data", *var);
			}
			return;
		}
	}

	const auto& serializers = getPolymorphicOutputSerializers(
			typeid(underlying_archive_t<Archive>), util::type_name<Archive>, objectType, std::is_abstract_v<T>);
	const void* object = serializers.downcast(var.get(), typeid(T));
	if (registerSavedPointer<Traits>(ar, var, object))
		serializers.save(&to_underlying_ar(ar), object);
}

/// Owner of a new object whose data is not loaded yet. A shared one is in the stored slot already: that is what
/// lets a cycle back to the object find it
template <class Pointer>
struct CreatedPointer {
	Pointer owner;
	/// The whole object
	void* object;
};

/// Object of the static type itself, polymorphic_id 0
template <class Traits, class Pointer>
CreatedPointer<Pointer> createExact([[maybe_unused]] detail::StoredInputPointer* stored) {
	using T = typename Traits::element_type;
	using NonConstT = std::remove_const_t<T>;

	if constexpr (makes_owner<Traits>) {
		auto made = Traits::make();
		NonConstT* object = made.get();
		stored->assign(typename Traits::stored_type(made), util::object_type<T>, &Traits::tag, &detail::polymorphicUpcast<NonConstT>, object);
		return {Pointer(std::move(made)), object};
	} else {
		NonConstT* object = access::construct<NonConstT>();
		Pointer owner = Traits::adopt(object);
		if constexpr (Traits::shared)
			stored->assign(owner, util::object_type<T>, &Traits::tag, &detail::polymorphicUpcast<NonConstT>, object);
		return {std::move(owner), object};
	}
}

/// Object of a registered type
template <class Traits, class Pointer>
CreatedPointer<Pointer> createRegistered([[maybe_unused]] detail::StoredInputPointer* stored, const InputSerializers& serializers) {
	using T = typename Traits::element_type;

	if constexpr (makes_owner<Traits>) {
		if constexpr (!std::is_same_v<typename Traits::stored_type, std::shared_ptr<void>>) {
			static_assert(false, unmade_smart_ptr_message<Pointer>());
		} else {
			std::shared_ptr<void> made = serializers.makeShared();
			void* object = made.get();
			auto* element = static_cast<T*>(serializers.upcast(object, typeid(T)));
			Pointer owner = Traits::share(made, element);
			stored->assign(std::move(made), serializers.objectType, &Traits::tag, serializers.upcast, object);

			return {std::move(owner), object};
		}
	} else {
		const auto [object, element] = serializers.construct(typeid(T));
		Pointer owner = Traits::adopt(static_cast<T*>(element));
		if constexpr (Traits::shared)
			stored->assign(owner, serializers.objectType, &Traits::tag, serializers.upcast, object);

		return {std::move(owner), object};
	}
}

/// Pointer to the object loaded earlier under ref
template <class Traits, class Pointer>
Pointer shareLoaded(detail::StoredInputPointer& stored, std::uint32_t ref) {
	using T = typename Traits::element_type;

	auto* element = static_cast<T*>(getLoadedElement(stored, ref, util::object_type<T>, Traits::tag));

	if constexpr (makes_owner<Traits>) {
		typename Traits::stored_type owner;
		stored.copyTo(&owner);
		return Traits::share(owner, element);
	} else {
		return Traits::adopt(element);
	}
}

template <class Traits, class Archive, class Pointer>
void loadPolymorphicPointer(Archive& ar, Pointer& var) {
	using T = typename Traits::element_type;

	detail::StoredInputPointer* stored = nullptr;
	if constexpr (Traits::shared) {
		std::uint32_t ref;
		ar.nvp("ref", ref);
		if (ref == 0) {
			var = Pointer();
			return;
		}

		const auto [stored_, new_] = ar.registerSmartPointer(ref);
		if (!new_) {
			var = shareLoaded<Traits, Pointer>(stored_, ref);
			return;
		}

		stored = &stored_;

	} else {
		bool valid;
		ar.nvp("valid", valid);
		if (!valid) {
			var = Pointer();
			return;
		}
	}

	polymorphic_id_t polymorphic_id;
	ar.nvp("polymorphic_id", polymorphic_id);

	if (polymorphic_id == 0) {
		// The static type is the dynamic type
		if constexpr (std::is_abstract_v<T> || !traits::is_default_constructible<T>) {
			// The pointer serializer of T is this one: the error has to come from here, not from a recursion
			throwNotDefaultConstructible(util::type_name<T>);
		} else {
			auto created = createExact<Traits, Pointer>(stored);
			ar.nvp("data", *static_cast<std::remove_const_t<T>*>(created.object));
			var = std::move(created.owner);
		}

		return;
	}

	const auto serializers = loadPolymorphicSerializers(ar, polymorphic_id);
	auto created = createRegistered<Traits, Pointer>(stored, serializers);
	serializers.load(&to_underlying_ar(ar), created.object);
	var = std::move(created.owner);
}

} // namespace vide::polymorphic_detail ===========================================================
namespace vide { // -------------------------------------------------------------------------------

/// Polymorphic pointers of every type smart_ptr_traits describes
template <class Pointer>
		requires polymorphic_detail::polymorphic_smart_ptr<Pointer>
struct serializer<Pointer> {
	template <class Archive>
	static void serialize(Archive& ar, Pointer& var, std::uint32_t) {
		if constexpr (Archive::is_output)
			polymorphic_detail::savePolymorphicPointer<smart_ptr_traits<Pointer>>(ar, var);
		else
			polymorphic_detail::loadPolymorphicPointer<smart_ptr_traits<Pointer>>(ar, var);
	}
};

} // namespace vide --------------------------------------------------------------------------------
