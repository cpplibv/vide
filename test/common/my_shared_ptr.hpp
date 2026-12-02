#pragma once

#include <cstddef>
#include <memory>
#include <new>
#include <utility>

#include <vide/smart_ptr_traits.hpp>


namespace my { // ----------------------------------------------------------------------------------

/// A pointer family of its own with an owner outside the object: it makes its objects from their size and alignment,
/// as a pointer without std::shared_ptr inside would
template <class T>
struct shared_ptr : std::shared_ptr<T> {
	using std::shared_ptr<T>::shared_ptr;

	shared_ptr() = default;
	shared_ptr(std::shared_ptr<T> base) :
		std::shared_ptr<T>(std::move(base)) {}
};

/// Releases an object made from an ObjectRecipe
struct RecipeDeleter {
	void (*destroy)(void* object) noexcept;
	std::size_t alignment;

	void operator()(const void* object) const noexcept {
		void* storage = const_cast<void*>(object);
		destroy(storage);
		::operator delete(storage, std::align_val_t{alignment});
	}
};

} // namespace my ----------------------------------------------------------------------------------

template <class T>
struct vide::smart_ptr_traits<my::shared_ptr<T>> {
	using element_type = T;
	using stored_type = my::shared_ptr<const void>;

	static stored_type make(const ObjectRecipe& recipe) {
		void* storage = ::operator new(recipe.size, std::align_val_t{recipe.alignment});
		try {
			recipe.construct(storage);
		} catch (...) {
			::operator delete(storage, std::align_val_t{recipe.alignment});
			throw;
		}
		return std::shared_ptr<const void>(storage, my::RecipeDeleter{recipe.destroy, recipe.alignment});
	}

	static my::shared_ptr<T> share(const stored_type& stored, T* element) {
		return my::shared_ptr<T>(stored, element); // Aliasing constructor
	}
};
