//

#pragma once

#include <vide/details/util.hpp>

#include <memory>
#include <typeinfo>


namespace vide::polymorphic_detail { // ------------------------------------------------------------

struct InputSerializers {
	using UpcastFn = void*(*)(void* object, const std::type_info& loadingType);

	/// A new object, not owned by anything yet, and its loadingType subobject
	struct Constructed {
		void* object;
		void* element;
	};

	/// Constructs the registered type; the object is released again if the upcast throws
	using ConstructFn = Constructed(*)(const std::type_info& loadingType);
	/// The registered type in one allocation with its control block, for std::shared_ptr
	using MakeSharedFn = std::shared_ptr<void>(*)();
	using LoadFn = void(*)(void* arPtr, void* object);

	/// The registered type
	util::ObjectType objectType;
	UpcastFn upcast;
	ConstructFn construct;
	MakeSharedFn makeShared;
	LoadFn load;
};

struct OutputSerializers {
	/// From the saving type (a base) to the registered type
	using DowncastFn = const void*(*)(const void* base, const std::type_info& savingType);
	/// Writes the polymorphic id, the name on its first use, then the data
	using SaveFn = void(*)(void* arPtr, const void* object);

	DowncastFn downcast;
	SaveFn save;
};

} // namespace vide::polymorphic_detail ------------------------------------------------------------
