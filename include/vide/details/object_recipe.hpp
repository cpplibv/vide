#pragma once

#include <vide/access.hpp>
#include <vide/smart_ptr_traits.hpp>

#include <cstddef>
#include <memory>
#include <type_traits>


namespace vide::detail { // ------------------------------------------------------------------------

/// Constructs through vide::access, so allocate_shared reaches private default constructors; slow to compile
template <class T>
struct AccessAllocator {
	using value_type = T;

	constexpr AccessAllocator() noexcept = default;

	template <class U>
	constexpr AccessAllocator(const AccessAllocator<U>&) noexcept {}

	[[nodiscard]] T* allocate(std::size_t n) {
		return std::allocator<T>{}.allocate(n);
	}

	void deallocate(T* p, std::size_t n) noexcept {
		std::allocator<T>{}.deallocate(p, n);
	}

	/// Value initializes, as new T()
	template <class U>
	void construct(U* p) {
		access::construct(p);
	}
};

template <class T, class U>
constexpr bool operator==(const AccessAllocator<T>&, const AccessAllocator<U>&) noexcept {
	return true;
}

template <class T>
void constructObject(void* storage) {
	T* object = static_cast<T*>(storage);
	access::construct(object);
}

template <class T>
void destroyObject(void* object) noexcept {
	static_cast<T*>(object)->~T();
}

template <class T>
std::shared_ptr<void> makeSharedObject() {
	// make_shared compiles far faster than allocate_shared with an allocator of its own
	if constexpr (std::is_default_constructible_v<T>)
		return std::make_shared<T>();
	else
		return std::allocate_shared<T>(AccessAllocator<T>{});
}

/// How a smart pointer makes a T, for pointers that make their objects themselves (smart_ptr_traits::make)
template <class T>
constexpr inline ObjectRecipe object_recipe{sizeof(T), alignof(T), &constructObject<T>, &destroyObject<T>, &makeSharedObject<T>};

} // namespace vide::detail ------------------------------------------------------------------------
