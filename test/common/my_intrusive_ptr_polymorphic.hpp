#pragma once

#include <vide/type/polymorphic.hpp>

#include "my_intrusive_ptr.hpp"
#include "serialization_calls.hpp"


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
