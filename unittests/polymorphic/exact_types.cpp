#include <vide/exception.hpp>
#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <string>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


// Pointers whose static type is the dynamic type of the object: saved without a polymorphic id, or loaded through
// the registered type itself


struct ExactBase {
	int value = 0;

	virtual ~ExactBase() = default;

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}
};

struct ExactDerived : ExactBase {
	int extra = 0;

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<ExactBase>(this);
		ar.nvp("extra", extra);
	}
};

/// Polymorphic, but no default constructor: nothing can load it
struct NotDefaultConstructible {
	int value;

	explicit NotDefaultConstructible(int value) :
		value(value) {}

	virtual ~NotDefaultConstructible() = default;

	template <typename Archive>
	void serialize(Archive& ar) {
		ar.nvp("value", value);
	}
};

VIDE_REGISTER_TYPE(ExactDerived)

TEST_CASE_TEMPLATE("polymorphic pointer to the dynamic type", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("saved through a base, loaded through the registered type itself") {
		auto object = std::make_shared<ExactDerived>();
		object->value = 1;
		object->extra = 2;

		const CallLog shared_calls;
		const auto shared = roundtrip_as<Ar, std::shared_ptr<ExactDerived>>(std::shared_ptr<ExactBase>{object});
		REQUIRE(shared);
		CHECK_EQ(shared->value, 1);
		CHECK_EQ(shared->extra, 2);
		shared_calls.check<ExactDerived>(1);

		const CallLog unique_calls;
		const auto unique = roundtrip_as<Ar, std::unique_ptr<ExactDerived>>(std::unique_ptr<ExactBase>{std::make_unique<ExactDerived>(*object)});
		REQUIRE(unique);
		CHECK_EQ(unique->value, 1);
		CHECK_EQ(unique->extra, 2);
		unique_calls.check<ExactDerived>(1);
	}

	SUBCASE("not default constructible") {
		// Saved without a polymorphic id, the static type is the one to construct
		const auto data = save<Ar>(std::make_shared<NotDefaultConstructible>(1));
		const std::string message = "Cannot load a polymorphic type '" + std::string(vide::util::type_name<NotDefaultConstructible>) +
				"' that is not default constructible";
		CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::shared_ptr<NotDefaultConstructible>>(data)), message.c_str(), vide::Exception);
	}
}
