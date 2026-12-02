#pragma once

#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/polymorphic_impl.hpp>
#include <vide/details/smart_ptr_protocol.hpp>
#include <vide/details/traits.hpp>
#include <vide/details/util.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_traits.hpp>
#include <vide/type/memory.hpp>
#include <vide/type/std_string.hpp>
#include <vide/traits/underlying_archive.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>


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

/// Keeps the registrations of a source file from being skipped. Dynamic initialization of a translation unit may be
/// deferred until something defined in it is odr-used, and a static or shared library may never be: its
/// VIDE_REGISTER_TYPE calls would not run. Place it in the source file holding the registrations, and
/// VIDE_FORCE_DYNAMIC_INIT with the same name in a header the users of those types include
#define VIDE_REGISTER_DYNAMIC_INIT(LibName)                \
	namespace vide::detail {                               \
	void VIDE_DLL_EXPORT dynamic_init_dummy_##LibName() {} \
	} /* namespace vide::detail */

/// Runs the registrations of the source file holding VIDE_REGISTER_DYNAMIC_INIT(LibName), see there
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
// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwUnregisteredPolymorphicType(const char* loadSave, const std::string& typeName, std::string_view archiveName) {
	throw vide::Exception(std::string("Trying to ") + loadSave + " an unregistered polymorphic type: " + typeName + " with " + std::string(archiveName) + ".\n"
			"Make sure your type is registered with VIDE_REGISTER_TYPE and that the archive "
			"you are using was included (and registered with VIDE_REGISTER_ARCHIVE) prior to calling VIDE_REGISTER_TYPE.\n"
			"If your type is already registered and you still see this error, you may need to use VIDE_REGISTER_DYNAMIC_INIT.");
}

/// Input binding registered under polymorphic_name for archive
// Template and VIDE_NOINLINE only to improve compile time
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
// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
VIDE_NOINLINE const OutputSerializers& getPolymorphicOutputSerializers(
		std::type_index archive, std::string_view archiveName, const std::type_info& objectType, bool isAbstract) {
	const auto& outputs = detail::PolymorphicRegistry::instance().outputs;
	const auto it = outputs.find({archive, std::type_index(objectType)});
	if (it == outputs.end())
		throwUnregisteredPolymorphicType(isAbstract ? "save [polymorphic abstract]" : "save [polymorphic not abstract]", util::demangle(objectType.name()), archiveName);
	return it->second;
}

/// Output binding registered for objectType with the archive of ar
template <class Archive>
const OutputSerializers& getPolymorphicOutputSerializers(Archive&, const std::type_info& objectType, bool isAbstract) {
	using Underlying = underlying_archive_t<Archive>;
	return getPolymorphicOutputSerializers(typeid(Underlying), util::type_name<Underlying>, objectType, isAbstract);
}

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwNotDefaultConstructible(std::string_view typeName) {
	throw Exception("Cannot load a polymorphic type '" + std::string(typeName) + "' that is not default constructible");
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

} // namespace vide::polymorphic_detail ===========================================================
namespace vide { // -------------------------------------------------------------------------------

/// Pointers to polymorphic types outside sealed hierarchies (vide/type/sealed.hpp), of every type smart_ptr_traits
/// describes. Stored with the polymorphic id of the dynamic type, and its registered name at the first use of the id.
/// Id 0 is the static type itself, which needs no registration
template <class Pointer>
		requires detail::polymorphic_smart_ptr<Pointer>
struct serializer<Pointer> {
	using Protocol = detail::smart_ptr_protocol<Pointer>;
	using T = typename Protocol::element_type;

	template <class Archive>
	static void serialize(Archive& ar, Pointer& var, std::uint32_t) {
		if constexpr (!Protocol::described)
			static_assert(false, detail::undescribed_smart_ptr_message<Pointer>());
		else if constexpr (Archive::is_output)
			save(ar, var);
		else
			load(ar, var);
	}

private:
	template <class Archive>
	static void save(Archive& ar, const Pointer& var) {
		const void* object = Protocol::saveHead(ar, var);
		if (object == nullptr)
			return;

		const std::type_info& objectType = typeid(*var);

		// An abstract T is never the dynamic type
		if constexpr (!std::is_abstract_v<T>) {
			if (objectType == typeid(T)) {
				ar.nvp("polymorphic_id", polymorphic_id_t{0});
				ar.nvp("data", *var);
				return;
			}
		}

		const auto& serializers = polymorphic_detail::getPolymorphicOutputSerializers(ar, objectType, std::is_abstract_v<T>);
		serializers.checkBase(typeid(T));
		serializers.save(&to_underlying_ar(ar), object);
	}

	template <class Archive>
	static void load(Archive& ar, Pointer& var) {
		const auto pending = Protocol::loadHead(ar, var);
		if (!pending)
			return;

		polymorphic_id_t polymorphic_id;
		ar.nvp("polymorphic_id", polymorphic_id);

		if (polymorphic_id != 0) {
			Protocol::loadRegistered(ar, var, pending, polymorphic_detail::loadPolymorphicSerializers(ar, polymorphic_id));
		} else if constexpr (std::is_abstract_v<T> || !traits::is_default_constructible<T>) {
			// The static type is the dynamic type. The pointer serializer of T is this one: the error has to come
			// from here, not from a recursion
			polymorphic_detail::throwNotDefaultConstructible(util::type_name<T>);
		} else {
			Protocol::template loadNew<typename Protocol::value_type>(ar, var, pending);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
