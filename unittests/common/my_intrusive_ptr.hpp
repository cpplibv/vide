//

#pragma once

#include <cstdint>
#include <string>
#include <type_traits>

#include <vide/access.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_tag.hpp>

#include "serialization_calls.hpp"



namespace my { // ----------------------------------------------------------------------------------

constexpr inline vide::SmartPtrTag type_tag_my_intrusive_ptr{"my::intrusive_ptr"};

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
		requires (!std::is_polymorphic_v<T>)
struct vide::serializer<my::intrusive_ptr<T>> {
	template <class Archive>
	static void serialize(Archive& ar, my::intrusive_ptr<T>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			if (!var) {
				ar.nvp("ref", std::uint32_t{0});
				return;
			}

			const auto* objectAddress = var.get();
			const auto [stored, ref, new_] = ar.registerSmartPointer(objectAddress);
			ar.nvp("ref", ref);
			if (new_) {
				stored.assign(var);
				ar.nvp("data", *objectAddress);
			}
		} else {
			std::uint32_t ref;
			ar.nvp("ref", ref);
			if (ref == 0) {
				var = nullptr;
				return;
			}

			const auto [stored, new_] = ar.registerSmartPointer(ref);
			if (new_) {
				using NonConstT = std::remove_const_t<T>;
				my::intrusive_ptr<NonConstT> ptr(::vide::access::construct<NonConstT>());
				NonConstT* objectAddress = ptr.get();
				stored.assign(ptr, vide::util::object_type<T>, &my::type_tag_my_intrusive_ptr);
				var = std::move(ptr);
				ar.nvp("data", *objectAddress);
				return;
			}

			if (stored.pointerType != &my::type_tag_my_intrusive_ptr)
				throw vide::Exception(
						"Type mismatch. Non-polymorphic pointer type '" + std::string(my::type_tag_my_intrusive_ptr.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as a different '" +
						std::string(stored.pointerType->name) + "' pointer type.");

			if (stored.objectType != vide::util::object_type<T>) // This check also handles any polymorphic mismatch
				throw vide::Exception(
						"Type mismatch. Non-polymorphic '" + std::string(my::type_tag_my_intrusive_ptr.name) + "' referenced with ref [" + std::to_string(ref) + "] was previously loaded as type '" +
						std::string(stored.objectType.name) + "' is now requested as type '" + std::string(vide::util::type_name<T>) + "'.");

			stored.copyTo(&var);
		}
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
