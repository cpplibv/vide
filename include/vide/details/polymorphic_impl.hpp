#pragma once

#include <vide/access.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/details/polymorphic_cast.hpp>
#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/object_recipe.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/traits/underlying_archive.hpp>

#include <cstddef>
#include <memory>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>


namespace vide {

/// Holds one marker function per VIDE_REGISTER_ARCHIVE: void registered(Archive*)
namespace archive_registry {}

namespace detail {

/// Holds one T, constructed at startup (or when its shared library loads)
///
/// Odr-using instance from instantiated code is enough, even from code that never runs;
/// the registrations below depend on that, a function static would wait for its first call.
///
/// Registrars living here are the only writers of PolymorphicRegistry. Afterwards it is
/// read-only, hence no locking: no library may be loaded while other threads serialize.
///
/// The registry carries no visibility attribute on purpose: it follows -fvisibility like these
/// registrars do, so a module that shares the registry also exports its registrars, which keeps
/// glibc from unloading it. A shared registry with hidden registrars dangles after dlclose.
template <class T>
struct VIDE_DLL_EXPORT StartupInstance {
	static inline const T instance{};
};

} // namespace detail

/* Registration */
namespace detail {

/// Pack of archive types
template <class... Archives>
struct archive_list {};

/// The archives of the VIDE_REGISTER_ARCHIVE declarations before the point of evaluation
consteval std::meta::info registered_archives() {
	// A local on purpose: GCC 16 evaluates members_of in a range-for initializer where this function is defined,
	// before any archive is registered
	const std::vector<std::meta::info> markers = members_of(^^archive_registry, std::meta::access_context::unchecked());
	std::vector<std::meta::info> archives;
	for (const std::meta::info marker : markers)
		archives.push_back(remove_pointer(type_of(parameters_of(marker)[0])));
	return substitute(^^archive_list, archives);
}

/// Qualified name of type, inline namespaces included. Empty for a type without a stable, unique one: a template
/// specialization, a local or unnamed class, a class in an unnamed namespace
consteval std::string qualifiedName(std::meta::info type) {
	if (!has_identifier(type) || has_template_arguments(type))
		return {};

	std::string name{identifier_of(type)};
	for (std::meta::info scope = parent_of(type); scope != ^^::; scope = parent_of(scope)) {
		if (!has_identifier(scope) || is_function(scope) || has_template_arguments(scope))
			return {};
		name = std::string(identifier_of(scope)) + "::" + name;
	}
	return name;
}

template <class T>
consteval std::string_view unnamed_polymorphic_type_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot name the polymorphic type [" + diagnostic_name<T>() + "] in archives: template specializations, local types\n"
			"    and types in unnamed namespaces have no stable name. Register it with VIDE_REGISTER_TYPE_WITH_NAME.\n");
}

/// Name of T in archives, its qualified name unless VIDE_REGISTER_TYPE_WITH_NAME gives one
template <class T>
constexpr inline const char* polymorphic_name = [] {
	if constexpr (qualifiedName(^^T).empty()) {
		static_assert(false, unnamed_polymorphic_type_message<T>());
		return "";
	} else {
		return std::define_static_string(qualifiedName(^^T));
	}
}();

/// Hash of an (archive, key) pair
struct ArchiveKeyHash {
	template <class Key>
	std::size_t operator()(const std::pair<std::type_index, Key>& key) const noexcept {
		return util::hash_combine(std::hash<std::type_index>{}(key.first), key.second);
	}
};

/// Bindings of the registered polymorphic types to the archives. Written only at startup, see StartupInstance
struct PolymorphicRegistry {
	/// Keyed by archive and registered type
	std::unordered_map<std::pair<std::type_index, std::type_index>, polymorphic_detail::OutputSerializers, ArchiveKeyHash> outputs;
	/// Keyed by archive and name; names are static strings, as long lived as the serializers
	std::unordered_map<std::pair<std::type_index, std::string_view>, polymorphic_detail::InputSerializers, ArchiveKeyHash> inputs;
	/// The first type registered under each name
	std::unordered_map<std::string_view, std::type_index> types;
	/// Another type registered under a name of types
	std::unordered_map<std::string_view, std::type_index> clashes;

	static PolymorphicRegistry& instance() {
		static PolymorphicRegistry registry;
		return registry;
	}

	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE static void addName(std::string_view name, std::type_index type) {
		auto& registry = instance();
		const auto [first, inserted] = registry.types.try_emplace(name, type);
		if (!inserted && first->second != type)
			registry.clashes.try_emplace(name, type);
	}

	/// Adds the serializers of type for archive; an existing entry is kept
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE static void addOutput(std::type_index archive, std::type_index type, std::string_view name, polymorphic_detail::OutputSerializers serializers) {
		addName(name, type);
		instance().outputs.try_emplace({archive, type}, serializers);
	}

	/// Adds the serializers of type, called name, for archive; an existing entry is kept
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE static void addInput(std::type_index archive, std::type_index type, std::string_view name, polymorphic_detail::InputSerializers serializers) {
		addName(name, type);
		instance().inputs.try_emplace({archive, name}, serializers);
	}

	/// Throws when two types are registered under name: data saved as one would load as the other
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE static void checkUniqueName(std::string_view name) {
		const auto& registry = instance();
		const auto clash = registry.clashes.find(name);
		if (clash == registry.clashes.end())
			return;
		throw Exception("The polymorphic name '" + std::string(name) + "' is registered for two types: '" + util::demangle(registry.types.at(name).name()) +
				"' and '" + util::demangle(clash->second.name()) + "'.\nGive one of them another name with VIDE_REGISTER_TYPE_WITH_NAME.");
	}
};

// Defined in details/archive_base.hpp
class InputArchiveBase;
class OutputArchiveBase;

/// A new T and its loadingType subobject. Archive independent on purpose: one instance per type
template <class T>
polymorphic_detail::InputSerializers::Constructed polymorphicConstruct(const std::type_info& loadingType) {
	auto object = std::unique_ptr<T>(access::construct<T>());
	void* element = polymorphicUpcast<T>(object.get(), loadingType);
	return {object.release(), element};
}

/// Registers the load of T through Archive, constructed at startup
template <class Archive, class T>
struct InputBindingCreator {
	InputBindingCreator() {
		polymorphic_detail::InputSerializers serializers;

		serializers.objectType = util::object_type<T>;
		serializers.upcast = &polymorphicUpcast<T>;
		serializers.construct = &polymorphicConstruct<T>;
		serializers.recipe = &object_recipe<T>;
		serializers.load = +[](void* arPtr, void* object) {
			Archive& ar = *static_cast<Archive*>(arPtr);
			ar.nvp("data", *static_cast<T*>(object));
		};

		PolymorphicRegistry::addInput(typeid(Archive), typeid(T), polymorphic_name<T>, serializers);
	}
};

/// Registers the save of T through Archive, constructed at startup
template <class Archive, class T>
struct OutputBindingCreator {
	/// Writes the id of T, and on its first use in ar its name
	static void writeMetadata(Archive& ar) {
		const char* name = polymorphic_name<T>;
		const auto [polymorphic_id, new_] = ar.registerPolymorphicType(name);
		ar.nvp("polymorphic_id", polymorphic_id);

		if (new_) {
			PolymorphicRegistry::checkUniqueName(name);
			std::string polymorphic_name_(name);
			ar.nvp("polymorphic_name", polymorphic_name_);
		}
	}

	OutputBindingCreator() {
		polymorphic_detail::OutputSerializers serializers;

		serializers.checkBase = &polymorphicCheckBase<T>;
		serializers.save = +[](void* arPtr, const void* object) {
			Archive& ar = *static_cast<Archive*>(arPtr);
			writeMetadata(ar);
			ar.nvp("data", *static_cast<const T*>(object));
		};

		PolymorphicRegistry::addOutput(typeid(Archive), typeid(T), polymorphic_name<T>, serializers);
	}
};

template <class T>
consteval std::string_view non_polymorphic_registration_message() {
	return diagnostic_message("    ERROR: Vide cannot register [" + diagnostic_name<T>() + "] as a polymorphic type: it has no virtual function.\n");
}

template <class T>
consteval std::string_view no_registered_archive_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot register the polymorphic type [" + diagnostic_name<T>() + "]: no archive is registered yet.\n"
			"    Include the archive headers before VIDE_REGISTER_TYPE.\n");
}

template <class T, class... Archives>
consteval std::string_view unserializable_registration_message() {
	std::string archives;
	((archives += (archives.empty() ? "" : ", ") + diagnostic_name<Archives>()), ...);
	return diagnostic_message(
			"    ERROR: Vide cannot register the polymorphic type [" + diagnostic_name<T>() + "]: none of the registered archives can serialize it.\n"
			"    Registered archives: " + archives + "\n");
}

/// Odr-uses the startup registrars of T for Archive, which is all a registration needs
template <class Archive, class T>
consteval void bindArchive() {
	if constexpr (serializable_with<Archive, T>) {
		if constexpr (Archive::is_output && std::is_base_of_v<OutputArchiveBase, Archive>)
			(void) &StartupInstance<OutputBindingCreator<Archive, T>>::instance;
		if constexpr (Archive::is_input && std::is_base_of_v<InputArchiveBase, Archive>)
			(void) &StartupInstance<InputBindingCreator<Archive, T>>::instance;
	}
}

/// Binds T to every archive in Archives that can serialize it; true, the result only feeds a static_assert
template <class T, class... Archives>
consteval bool registerType(archive_list<Archives...>) {
	if constexpr (!std::is_polymorphic_v<T>) {
		static_assert(false, non_polymorphic_registration_message<T>());
	} else if constexpr (std::is_abstract_v<T>) {
		// Never the dynamic type of an object: nothing to bind
	} else if constexpr (sizeof...(Archives) == 0) {
		static_assert(false, no_registered_archive_message<T>());
	} else if constexpr (!(serializable_with<Archives, T> || ...)) {
		static_assert(false, unserializable_registration_message<T, Archives...>());
	} else {
		(bindArchive<Archives, T>(), ...);
	}

	return true;
}

} // namespace detail
} // namespace vide
