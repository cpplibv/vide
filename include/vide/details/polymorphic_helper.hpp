#pragma once

#include <vide/details/stored_smart_ptr.hpp>
#include <vide/details/util.hpp>
#include <vide/smart_ptr_traits.hpp>

#include <typeinfo>


namespace vide::polymorphic_detail { // ------------------------------------------------------------

struct InputSerializers {
	/// A new object, not owned by anything yet, and its loadingType subobject
	struct Constructed {
		void* object;
		void* element;
	};

	/// Constructs the registered type with new; the object is released again if the upcast throws
	using ConstructFn = Constructed(*)(const std::type_info& loadingType);
	using LoadFn = void(*)(void* arPtr, void* object);

	/// The registered type
	util::ObjectType objectType;
	detail::UpcastFn upcast;
	ConstructFn construct;
	/// The registered type, for pointers that make their objects
	const ObjectRecipe* recipe;
	LoadFn load;
};

struct OutputSerializers {
	/// Throws unless the registered type can be restored through a pointer to savingType
	using CheckBaseFn = void(*)(const std::type_info& savingType);
	/// Writes the polymorphic id, the name on its first use, then the data of the whole object
	using SaveFn = void(*)(void* arPtr, const void* object);

	CheckBaseFn checkBase;
	SaveFn save;
};

} // namespace vide::polymorphic_detail ------------------------------------------------------------
