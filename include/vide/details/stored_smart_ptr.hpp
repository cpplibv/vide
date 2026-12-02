#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/util.hpp>
#include <vide/macros.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <new>
#include <string_view>
#include <type_traits>
#include <typeinfo>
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

/// The loadingType subobject of the whole object at object; throws when the object has no such base to reach
using UpcastFn = void* (*)(void* object, const std::type_info& loadingType);

/// Smart pointers of one template, which can share an object loaded by another one; compared by address
struct SmartPtrFamily {
	/// The template: "std::shared_ptr"
	std::string_view name;
};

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

	/// The pointer emplaced, as its own type
	template <typename Pointer>
	[[nodiscard]] const Pointer& get() const {
		assert(deleteFn != nullptr);
		return *std::launder(reinterpret_cast<const Pointer*>(storage));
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
	util::ObjectType objectType = util::object_type<void>;
	const SmartPtrFamily* family = nullptr;
	/// nullptr for a non-polymorphic object: it converts to no other type
	UpcastFn upcast = nullptr;
	/// The whole object
	void* object = nullptr;

	template <typename PointerArg>
	void assign(PointerArg&& pointer_, util::ObjectType objectType_, const SmartPtrFamily& family_,
			UpcastFn upcast_, void* object_) {
		using Pointer = std::remove_cvref_t<PointerArg>;
		// A branch of its own: the placement new would follow up with a warning
		if constexpr (sizeof(Pointer) > SmartPtrMaxSize) {
			static_assert(false, oversized_smart_ptr_message<Pointer>());
		} else {
			objectType = objectType_;
			family = &family_;
			upcast = upcast_;
			object = object_;
			emplace<Pointer>(std::forward<PointerArg>(pointer_));
		}
	}
};

// -------------------------------------------------------------------------------------------------

struct StoredOutputPointer : StoredPointer {
	std::uint32_t ref = 0;

	template <typename PointerArg>
	void assign(PointerArg&& pointer_) {
		using Pointer = std::remove_cvref_t<PointerArg>;
		// A branch of its own: the placement new would follow up with a warning
		if constexpr (sizeof(Pointer) > SmartPtrMaxSize)
			static_assert(false, oversized_smart_ptr_message<Pointer>());
		else
			emplace<Pointer>(std::forward<PointerArg>(pointer_));
	}
};

} // namespace vide::detail ------------------------------------------------------------------------
