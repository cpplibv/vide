//

#pragma once

#include <vide/details/function_ref.hpp>
#include <vide/details/util.hpp>

#include <typeindex>


namespace vide::polymorphic_detail { // ------------------------------------------------------------

struct InputSerializers {

	using UpcastFn = void*(*)(void* objectAddress, const std::type_info& loadingType);
	using GenericSerializer = void(*)(void* arPtr, const std::type_info& loadingType, function_ref<void(void*, void*, const util::ObjectType&)> registerFn);

	UpcastFn upcast;
	GenericSerializer generic_ptr;
};

struct OutputSerializers {
	/// From the saving type (a base) to the registered type
	using DowncastFn = const void*(*)(const void* base, const std::type_info& savingType);
	using GenericSerializer = void(*)(void* arPtr, const void* objectAddress);

	DowncastFn downcast;
	GenericSerializer generic_ptr;
};

} // namespace vide::polymorphic_detail ------------------------------------------------------------
