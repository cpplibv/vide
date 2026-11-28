//

#pragma once

#include <vide/smart_ptr_traits.hpp>
#include <vide/types/polymorphic.hpp>

#include "my_intrusive_ptr.hpp"
#include "serialization_calls.hpp"


template <class T>
struct vide::smart_ptr_traits<my::intrusive_ptr<T>> {
	using element_type = T;
	static constexpr bool shared = true;
	static constexpr const SmartPtrTag& tag = my::type_tag_my_intrusive_ptr;

	static my::intrusive_ptr<T> adopt(T* element) {
		return my::intrusive_ptr<T>(element);
	}
};

struct TestRefCountedPolymorphic {
	mutable int ref_count = 0;
	int value = 0;

public:
	TestRefCountedPolymorphic() = default;
	virtual ~TestRefCountedPolymorphic() = default;
	explicit TestRefCountedPolymorphic(int value) : value(value) {
	}

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}

	[[nodiscard]] bool operator==(const TestRefCountedPolymorphic& other) const {
		return value == other.value;
	}
};

// -------------------------------------------------------------------------------------------------
