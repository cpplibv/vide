#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/smart_ptr_tag.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <utility>


namespace vide::detail { // ------------------------------------------------------------------------

constexpr inline std::size_t SmartPtrMaxSize = VIDE_SMART_PTR_MAX_SIZE;

template <class Pointer>
consteval std::string_view oversized_smart_ptr_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot track the smart pointer [" + diagnostic_name<Pointer>() + "]: it takes " + diagnostic_number(sizeof(Pointer)) +
			" bytes, VIDE_SMART_PTR_MAX_SIZE allows " + diagnostic_number(SmartPtrMaxSize) + ".\n"
			"    Define VIDE_SMART_PTR_MAX_SIZE to at least " + diagnostic_number(sizeof(Pointer)) + ", project wide: every translation unit must agree.\n");
}

// -------------------------------------------------------------------------------------------------

/// One smart pointer of any type up to SmartPtrMaxSize bytes, type erased: kept in place, destroyed with its own type
class StoredPointer {
	using DeleteFn = void(*)(void* self);

protected:
	alignas(sizeof(void*)) std::byte storage[SmartPtrMaxSize]{};

private:
	/// nullptr until emplace(): an entry stays empty when serialization threw before its pointer existed
	DeleteFn deleteFn = nullptr;

public:
	StoredPointer() = default;
	StoredPointer(const StoredPointer&) = delete;
	StoredPointer(StoredPointer&&) = delete;
	StoredPointer& operator=(const StoredPointer&) = delete;
	StoredPointer& operator=(StoredPointer&&) = delete;

	~StoredPointer() {
		if (deleteFn != nullptr)
			deleteFn(storage);
	}

	[[nodiscard]] bool isAssigned() const {
		return deleteFn != nullptr;
	}

protected:
	template <typename Pointer, typename PointerArg>
	void emplace(PointerArg&& pointer) {
		assert(deleteFn == nullptr);
		deleteFn = +[](void* self) {
			static_cast<Pointer*>(self)->~Pointer();
		};
		new(storage) Pointer(std::forward<PointerArg>(pointer));
	}
};

// -------------------------------------------------------------------------------------------------

struct StoredInputPointer : StoredPointer {
	using AssignFn = void(*)(void* to, const void* from);

	util::ObjectType objectType = util::object_type<void>;
	const SmartPtrTag* pointerType = nullptr;
	polymorphic_detail::InputSerializers::UpcastFn upcast = nullptr;
	/// The whole object, nullptr when the pointer was stored without an upcast
	void* object = nullptr;

private:
	AssignFn assignFn = nullptr;

public:
	template <typename PointerArg>
	void assign(PointerArg&& pointer_, util::ObjectType objectType_, const SmartPtrTag* pointerType_,
			polymorphic_detail::InputSerializers::UpcastFn upcast_ = nullptr, void* object_ = nullptr) {
		using Pointer = std::remove_reference_t<PointerArg>;
		// A branch of its own: the placement new would follow up with a warning
		if constexpr (sizeof(Pointer) > SmartPtrMaxSize) {
			static_assert(false, oversized_smart_ptr_message<Pointer>());
		} else {
			objectType = objectType_;
			pointerType = pointerType_;
			upcast = upcast_;
			object = object_;
			assignFn = +[](void* to, const void* from) {
				*static_cast<Pointer*>(to) = *static_cast<const Pointer*>(from);
			};
			emplace<Pointer>(std::forward<PointerArg>(pointer_));
		}
	}

	/// Throws unless the pointer loaded under ref holds a objectType_ through pointerType_, loaded without polymorphism
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE void checkLoaded(std::uint32_t ref, const util::ObjectType& objectType_, const SmartPtrTag& pointerType_) const {
		if (pointerType != &pointerType_)
			throw Exception(
					"Type mismatch. Non-polymorphic pointer type '" + std::string(pointerType_.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as a different '" +
					std::string(pointerType->name) + "' pointer type.");

		// Also catches a polymorphic object: no polymorphic type is the objectType_ of a non-polymorphic pointer
		if (objectType != objectType_)
			throw Exception(
					"Type mismatch. Non-polymorphic '" + std::string(pointerType_.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as type '" +
					std::string(objectType.name) + "' is now requested as type '" + std::string(objectType_.name) + "'.");
	}

	void copyTo(void* pointer) {
		assert(assignFn != nullptr);
		assignFn(pointer, storage);
	}
};

// -------------------------------------------------------------------------------------------------

struct StoredOutputPointer : StoredPointer {
	std::uint32_t ref = 0;

	template <typename PointerArg>
	void assign(PointerArg&& pointer_) {
		using Pointer = std::remove_reference_t<PointerArg>;
		// A branch of its own: the placement new would follow up with a warning
		if constexpr (sizeof(Pointer) > SmartPtrMaxSize)
			static_assert(false, oversized_smart_ptr_message<Pointer>());
		else
			emplace<Pointer>(std::forward<PointerArg>(pointer_));
	}
};

} // namespace vide::detail ------------------------------------------------------------------------
