#include <vide/type/reflection.hpp>
#include <vide/type/std_optional.hpp>
#include <vide/type/std_string.hpp>
#include <vide/type/std_vector.hpp>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


struct is_odd {
	template <typename T>
	static void operator()(const T& var) {
		if (var % 2 == 0)
			throw vide::Exception("Is-odd validation failed during serialization: object is even.");
	}
};

/// Constrained on purpose: callable with the vector member, not with the enclosing struct
struct nonempty_range {
	template <std::ranges::range R>
	static void operator()(const R& range) {
		if (std::ranges::empty(range))
			throw vide::Exception("Non-empty range validation failed during serialization: range is empty.");
	}
};

// Values differ from the defaults, so a skipped load cannot pass as equal

struct [[=vide::reflect]] Empty {
	bool operator==(const Empty&) const = default;
};

struct [[=vide::reflect]] One {
	int a = 1;
	bool operator==(const One&) const = default;
};

struct [[=vide::reflect]] Three {
	int a = 2;
	int b = 3;
	int c = 4;
	bool operator==(const Three&) const = default;
};

struct [[=vide::reflect]] Nested {
	Empty a;
	One b;
	Three c;
	bool operator==(const Nested&) const = default;
};

struct [[=vide::reflect]] NestedVersioned {
	static constexpr std::uint32_t serialize_class_version = 100;
	Empty a;
	One b;
	Three c;
	bool operator==(const NestedVersioned&) const = default;
};

/// Members with their own serialization functions; reflection must call each of them once
struct [[=vide::reflect]] WithSampleStructs {
	StructInternalSerialize a;
	StructInternalSplit b;
	StructExternalSerialize c;
	StructExternalSplit d;
	bool operator==(const WithSampleStructs&) const = default;
};

struct [[=vide::reflect]] Validated {
	[[=vide::notnull]]
	[[=is_odd{}]]
	int a = 1;
	bool operator==(const Validated&) const = default;
};

struct [[=vide::reflect]] ValidatedWithUnrelatedAnnotation {
	[[=3]] // Not a validator, must be ignored
	[[=vide::notnull]]
	int a = 1;
	bool operator==(const ValidatedWithUnrelatedAnnotation&) const = default;
};

struct [[=vide::reflect]] ValidatedRange {
	[[=nonempty_range{}]]
	std::vector<int> values = {1};
	bool operator==(const ValidatedRange&) const = default;
};

/// Wrapper validators as annotations
struct [[=vide::reflect]] ValidatedWrapped {
	[[=vide::ranged(vide::utf8)]]
	std::vector<std::string> names = {"a"};
	[[=vide::indirect(vide::notempty)]]
	[[=vide::indirect_maxsize(2)]]
	std::optional<std::vector<int>> values = std::vector{1};
	bool operator==(const ValidatedWrapped&) const = default;
};

struct [[=vide::reflect]] DerivedFromSample : StructInternalSerialize {
	int d = 1;
	bool operator==(const DerivedFromSample&) const = default;
};

struct [[=vide::reflect]] DerivedFromReflected : Three {
	int d = 5;
	bool operator==(const DerivedFromReflected&) const = default;
};

struct [[=vide::reflect]] Left : virtual StructInternalSplit {
	int l = 0;
	bool operator==(const Left&) const = default;
};

struct [[=vide::reflect]] Right : virtual StructInternalSplit {
	int r = 0;
	bool operator==(const Right&) const = default;
};

struct [[=vide::reflect]] Diamond : Left, Right {
	int d = 0;

	Diamond() = default;
	Diamond(int x, int y, int l_, int r_, int d) :
		StructInternalSplit(x, y),
		d(d) {
		l = l_;
		r = r_;
	}

	bool operator==(const Diamond&) const = default;
};

struct Mixin {
	bool operator==(const Mixin&) const = default;
};

struct [[=vide::reflect]] WithMixin : Mixin {
	int a = 1;
	bool operator==(const WithMixin&) const = default;
};

/// Inherits the annotation of none of its bases
struct NotOptedIn : One {
	int b = 2;
};

static_assert(!vide::serializable_with<vide::BinaryOutputArchive, NotOptedIn>);

std::string without_whitespace(std::string text) {
	std::erase_if(text, [](unsigned char c) { return std::isspace(c); });
	return text;
}

TEST_CASE_TEMPLATE("reflection", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("members") {
		check_roundtrip<Ar>(Empty{});
		check_roundtrip<Ar>(One{7});
		check_roundtrip<Ar>(Three{7, 8, 9});
		check_roundtrip<Ar>(Nested{{}, {7}, {8, 9, 10}});
		check_roundtrip<Ar>(NestedVersioned{{}, {7}, {8, 9, 10}});
	}

	SUBCASE("members with their own serialization functions") {
		check_roundtrip<Ar>(WithSampleStructs{{1, 2}, {3, 4}, {5, 6}, {7, 8}});
	}

	SUBCASE("annotated validators") {
		check_roundtrip<Ar>(Validated{7});
		CHECK_FALSE(saves<Ar>(Validated{0})); // notnull
		CHECK_FALSE(saves<Ar>(Validated{2})); // is_odd

		check_roundtrip<Ar>(ValidatedWithUnrelatedAnnotation{2});
		CHECK_FALSE(saves<Ar>(ValidatedWithUnrelatedAnnotation{0}));

		check_roundtrip<Ar>(ValidatedRange{{7, 8}});
		CHECK_FALSE(saves<Ar>(ValidatedRange{{}}));

		check_roundtrip<Ar>(ValidatedWrapped{{"b", "\xC3\xA9"}, std::vector{7, 8}});
		check_roundtrip<Ar>(ValidatedWrapped{{"b"}, std::nullopt});
		CHECK_FALSE(saves<Ar>(ValidatedWrapped{{"\xFF"}, std::nullopt})); // ranged(utf8)
		CHECK_FALSE(saves<Ar>(ValidatedWrapped{{"b"}, std::vector<int>{}})); // indirect(notempty)
		CHECK_FALSE(saves<Ar>(ValidatedWrapped{{"b"}, std::vector{7, 8, 9}})); // indirect_maxsize
	}

	SUBCASE("bases") {
		check_roundtrip<Ar>(DerivedFromSample{{7, 8}, 9});
		check_roundtrip<Ar>(DerivedFromReflected{{7, 8, 9}, 10});
		check_roundtrip<Ar>(Diamond{7, 8, 9, 10, 11}); // The virtual base once
		check_roundtrip<Ar>(WithMixin{{}, 7});
	}
}

TEST_CASE("reflection names members after their identifiers") {
	CHECK_EQ(without_whitespace(save<JSONArchives>(Nested{{}, {7}, {8, 9, 10}})),
			R"({"value0":{"a":{},"b":{"a":7},"c":{"a":8,"b":9,"c":10}}})");
}

TEST_CASE("reflection serializes bases before members") {
	CHECK_EQ(without_whitespace(save<JSONArchives>(DerivedFromReflected{{7, 8, 9}, 10})),
			R"({"value0":{"value0":{"a":7,"b":8,"c":9},"d":10}})");
}
