#pragma once

#include <cstddef>
#include <memory>


namespace vide { // --------------------------------------------------------------------------------

/// A type known only at runtime, the way a smart pointer creates objects of it: a registered polymorphic type, or any
/// other loaded through a pointer that makes its objects
struct ObjectRecipe {
	std::size_t size;
	std::size_t alignment;
	/// Value initializes an object in storage of size and alignment. May throw, the storage stays the caller's then
	void (*construct)(void* storage);
	/// Destroys the object constructed at storage, without releasing the storage
	void (*destroy)(void* object) noexcept;
	/// Object and std::shared_ptr control block in a single allocation; for pointers built on std::shared_ptr, where
	/// size and alignment cannot reach the control block
	std::shared_ptr<void> (*makeShared)();
};

/// Describes a smart pointer type to vide: every pointer it describes serializes, to polymorphic and sealed classes
/// too. Specialize it for a pointer of your own; vide/type/memory.hpp has the std ones.
/// The pointer is null when default constructed, move assignable, converts to bool and reaches its element through
/// operator*. A shared object loaded through one pointer template cannot be referenced again through another.
///
/// A pointer owning an object made by new (std::unique_ptr, intrusive counting) adopts it, and owns it even when
/// adopt() throws, as std::shared_ptr(T*) does:
///
///     template <class T>
///     struct vide::smart_ptr_traits<my::intrusive_ptr<T>> {
///         using element_type = T;
///         static constexpr bool shared = true; // Saved once, every ref to the object loads the same one
///
///         static my::intrusive_ptr<T> adopt(T* element) {
///             return my::intrusive_ptr<T>(element);
///         }
///     };
///
/// A shared pointer with an owner of its own (std::shared_ptr) makes the object, keeps its owner as stored_type, the
/// same for every T as a later ref may name another base, and shares it:
///
///     template <class T>
///     struct vide::smart_ptr_traits<my::shared_ptr<T>> {
///         using element_type = T;
///         using stored_type = my::shared_ptr<void>;
///
///         static stored_type make(const vide::ObjectRecipe& recipe); // get() of the result is the new object
///
///         static my::shared_ptr<T> share(const stored_type& stored, T* element) {
///             return my::shared_ptr<T>(stored, element); // Another owner, pointing into stored
///         }
///     };
template <class Pointer>
struct smart_ptr_traits;

} // namespace vide --------------------------------------------------------------------------------
