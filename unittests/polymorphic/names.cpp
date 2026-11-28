//

#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <string>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"
#include "common/shared_ptr_helpers.hpp"


namespace names_test { // -------------------------------------------------------------------------

struct Base {
	virtual ~Base() = default;
	template <typename Archive> void serialize(Archive&) {}
};

struct Plain final : Base {
	int value = 0;
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}
};

inline namespace v2 {
struct Versioned final : Base {
	int value = 0;
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}
};
} // namespace v2

template <typename A, typename B>
struct Pair final : Base {
	A first{};
	B second{};
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("first", first);
		ar.nvp("second", second);
	}
};

// Two types under one name: Taken by its qualified name, Impostor on purpose
struct Taken final : Base {
	template <typename Archive> void serialize(Archive&) {}
};
struct Impostor final : Base {
	template <typename Archive> void serialize(Archive&) {}
};

} // namespace names_test -------------------------------------------------------------------------

VIDE_REGISTER_TYPE(names_test::Plain)
VIDE_REGISTER_TYPE(names_test::Versioned)
VIDE_REGISTER_TYPE_WITH_NAME("pair.int.long", names_test::Pair<int, long>)
VIDE_REGISTER_TYPE(names_test::Taken)
VIDE_REGISTER_TYPE_WITH_NAME("names_test::Taken", names_test::Impostor)

TEST_CASE_TEMPLATE("polymorphic type names", Ar, VIDE_ALL_ARCHIVES) {
	using namespace names_test;

	SUBCASE("qualified name") {
		auto plain = std::make_shared<Plain>();
		plain->value = 7;
		const std::string data = save<Ar>(std::shared_ptr<Base>(plain));
		CHECK_NE(data.find("names_test::Plain"), std::string::npos);
		const auto loaded = dcast<Plain>(load<Ar, std::shared_ptr<Base>>(data));
		REQUIRE(loaded);
		CHECK_EQ(loaded->value, 7);
	}

	SUBCASE("inline namespaces are part of the name") {
		const std::string data = save<Ar>(std::shared_ptr<Base>(std::make_shared<Versioned>()));
		CHECK_NE(data.find("names_test::v2::Versioned"), std::string::npos);
		CHECK(dcast<Versioned>(load<Ar, std::shared_ptr<Base>>(data)));
	}

	SUBCASE("own name, template arguments with a comma") {
		auto pair = std::make_shared<Pair<int, long>>();
		pair->first = 1;
		pair->second = 2;
		const std::string data = save<Ar>(std::shared_ptr<Base>(pair));
		CHECK_NE(data.find("pair.int.long"), std::string::npos);
		const auto loaded = dcast<Pair<int, long>>(load<Ar, std::shared_ptr<Base>>(data));
		REQUIRE(loaded);
		CHECK_EQ(loaded->first, 1);
		CHECK_EQ(loaded->second, 2);
	}

	SUBCASE("two types under one name") {
		CHECK_THROWS_WITH_AS((std::ignore = save<Ar>(std::shared_ptr<Base>(std::make_shared<Impostor>()))),
				doctest::Contains("The polymorphic name 'names_test::Taken' is registered for two types"), // In registration order, which startup decides
				vide::Exception);
		CHECK_THROWS_AS((std::ignore = save<Ar>(std::shared_ptr<Base>(std::make_shared<Taken>()))), vide::Exception);
	}
}
