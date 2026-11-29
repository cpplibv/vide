#pragma once

#include <vide/access.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/smart_ptr_tag.hpp>

#include <cstddef>
#include <memory>
#include <string_view>
#include <type_traits>


namespace vide { // --------------------------------------------------------------------------------

/// Describes a smart pointer type to the polymorphic pointer serializer; specialize it to serialize the pointer.
/// Every pointer gives:
///   element_type            the pointed to type
///   shared                  tracked by ref: an object is saved once, every ref to it loads as the same object
///   tag                     const SmartPtrTag&, shared pointers only; ties a ref to one pointer family
/// A pointer that owns through a raw pointer (std::unique_ptr, intrusive counting) gives:
///   adopt(element)          owner of a newly loaded object; owns it even when it throws, as std::shared_ptr(T*)
///                           A shared one is kept by the archive, a later ref adopts the element again
/// A shared pointer with a control block outside the object gives instead:
///   make()                  owner of a new object, typed for the non-const element_type; std::shared_ptr only so far,
///                           the registry makes the derived objects
///   stored_type             what the archive keeps per ref, made from make(); one type for every element_type of the
///                           family: a later ref may name another base
///   share(stored, element)  another owner, pointing to the element subobject
template <class Pointer>
struct smart_ptr_traits;

} // namespace vide --------------------------------------------------------------------------------

namespace vide::detail { // ------------------------------------------------------------------------

template <class T, class D>
consteval std::string_view custom_deleter_load_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot load [" + diagnostic_name<std::unique_ptr<T, D>>() + "]: it creates the object with new, which only\n"
			"    std::default_delete releases. Specialize vide::serializer for this pointer to load it through its own allocation.\n");
}

template <class T, class D>
consteval std::string_view unique_ptr_array_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize [" + diagnostic_name<std::unique_ptr<T, D>>() + "]: the pointer does not know the length of its array.\n"
			"    Use std::vector or a std::unique_ptr to std::array instead.\n");
}

/// The only deleter matching the new of a loaded object
template <class T, class D>
constexpr inline bool loadable_deleter = std::is_same_v<D, std::default_delete<T>>;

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

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

constexpr inline SmartPtrTag type_tag_std_shared_ptr{"std::shared_ptr"};

template <class T>
struct smart_ptr_traits<std::shared_ptr<T>> {
	using element_type = T;
	static constexpr bool shared = true;
	static constexpr const SmartPtrTag& tag = type_tag_std_shared_ptr;
	using stored_type = std::shared_ptr<void>;

	/// One allocation for the object and its control block
	static std::shared_ptr<std::remove_const_t<T>> make() {
		using NonConstT = std::remove_const_t<T>;
		// make_shared compiles far faster than allocate_shared with an allocator of its own
		if constexpr (std::is_default_constructible_v<NonConstT>)
			return std::make_shared<NonConstT>();
		else
			return std::allocate_shared<NonConstT>(detail::AccessAllocator<NonConstT>{});
	}

	static std::shared_ptr<T> share(const stored_type& stored, T* element) {
		return std::shared_ptr<T>(stored, element); // Aliasing constructor
	}
};

template <class T, class D>
struct smart_ptr_traits<std::unique_ptr<T, D>> {
	using element_type = T;
	static constexpr bool shared = false;

	static std::unique_ptr<T, D> adopt(T* element) {
		if constexpr (!detail::loadable_deleter<T, D>)
			static_assert(false, detail::custom_deleter_load_message<T, D>());
		return std::unique_ptr<T, D>(element);
	}
};

} // namespace vide --------------------------------------------------------------------------------
