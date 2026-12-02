#pragma once

#include <cstddef>
#include <type_traits>

#include <vide/smart_ptr_traits.hpp>

#include "serialization_calls.hpp"


namespace my { // ----------------------------------------------------------------------------------

template <typename T>
struct intrusive_ptr {
	T* ptr = nullptr;

	intrusive_ptr() = default;

	explicit intrusive_ptr(T* p) :
		ptr(p) {
		if (ptr)
			++ptr->ref_count;
	}

	intrusive_ptr(const intrusive_ptr& other) :
		ptr(other.ptr) {
		if (ptr)
			++ptr->ref_count;
	}

	intrusive_ptr(intrusive_ptr&& other) :
		ptr(other.ptr) {
		other.ptr = nullptr;
	}

	template <typename K>
			requires std::is_convertible_v<K*, T*>
	intrusive_ptr(const intrusive_ptr<K>& other) :
		ptr(other.ptr) {
		if (ptr)
			++ptr->ref_count;
	}

	template <typename K>
			requires std::is_convertible_v<K*, T*>
	intrusive_ptr(intrusive_ptr<K>&& other) :
		ptr(other.ptr) {
		other.ptr = nullptr;
	}

	intrusive_ptr& operator=(const intrusive_ptr& other) {
		if (ptr)
			if (--ptr->ref_count == 0)
				delete ptr;

		ptr = other.ptr;
		if (ptr)
			++ptr->ref_count;
		return *this;
	}

	intrusive_ptr& operator=(intrusive_ptr&& other) {
		if (ptr)
			if (--ptr->ref_count == 0)
				delete ptr;

		ptr = other.ptr;
		other.ptr = nullptr;
		return *this;
	}

	template <typename K>
			requires std::is_convertible_v<K*, T*>
	intrusive_ptr& operator=(const intrusive_ptr<K>& other) {
		if (ptr)
			if (--ptr->ref_count == 0)
				delete ptr;

		ptr = other.ptr;
		if (ptr)
			++ptr->ref_count;
		return *this;
	}

	template <typename K>
			requires std::is_convertible_v<K*, T*>
	intrusive_ptr& operator=(intrusive_ptr<K>&& other) {
		if (ptr)
			if (--ptr->ref_count == 0)
				delete ptr;

		ptr = other.ptr;
		other.ptr = nullptr;
		return *this;
	}

	~intrusive_ptr() {
		if (ptr)
			if (--ptr->ref_count == 0)
				delete ptr;
	}

	intrusive_ptr& operator=(std::nullptr_t) {
		if (ptr) {
			if (--ptr->ref_count == 0)
				delete ptr;
			ptr = nullptr;
		}
		return *this;
	}

	explicit operator bool() const noexcept {
		return ptr != nullptr;
	}

	T& operator*() const noexcept {
		return *ptr;
	}

	[[nodiscard]] T* get() const noexcept {
		return ptr;
	}
};

} // namespace my ----------------------------------------------------------------------------------

template <class T>
struct vide::smart_ptr_traits<my::intrusive_ptr<T>> {
	using element_type = T;
	static constexpr bool shared = true;

	static my::intrusive_ptr<T> adopt(T* element) {
		return my::intrusive_ptr<T>(element);
	}
};

struct TestRefCounted {
	mutable int ref_count = 0;
	int value = 0;

public:
	TestRefCounted() = default;
	explicit TestRefCounted(int value) : value(value) {
	}

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}

	[[nodiscard]] bool operator==(const TestRefCounted& other) const {
		return value == other.value;
	}
};

// -------------------------------------------------------------------------------------------------
