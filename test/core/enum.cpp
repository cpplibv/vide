#include <vide/enum.hpp>

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"


namespace { // ------------------------------------------------------------------------------------------

// --- No domain: the enumerators, unbounded without any --------------------------------------------------------------

enum class test_nospec_empty : int32_t {};

enum class test_nospec : int32_t {
	a,
	b,
	c,
};

enum class test_nospec_sparse : int32_t {
	read = 1,
	write = 4,
};

/// Annotations that are no domain are ignored, like [[=3]] on a reflected member
enum class [[=3]] test_nospec_unrelated_annotation : int32_t {
	a [[=4]],
};

static_assert(vide::enum_domain::is_unbounded<test_nospec_empty>);
static_assert(vide::enum_domain::is_binary_serializable<test_nospec_empty>);
static_assert(!vide::enum_domain::is_unbounded<test_nospec>);
static_assert(!vide::enum_domain::is_binary_serializable<test_nospec>);
static_assert(!vide::enum_domain::is_unbounded<test_nospec_unrelated_annotation>);

// --- Annotations on the enum -----------------------------------------------------------------------------------------

enum class [[=vide::unbounded]] test_unbounded : int32_t {
	a,
	b,
};

enum class [[=vide::enumerators]] test_enumerators_contiguous : int32_t {
	b = 1,
	a = 0,
	c = 2,
	alias = c,
};

enum class [[=vide::enumerators]] test_enumerators_sparse : int32_t {
	low = -40,
	zero = 0,
	read = 1,
	write = 4,
	high = 1000,
};

enum class [[=vide::enumerators]] test_enumerators_unsigned : uint8_t {
	a = 3,
	b = 255,
};

enum class [[=vide::enumerators]] test_enumerators_char : char {
	a = 'a',
	b = 'b',
};

enum class [[=vide::end_value(3)]] test_end_value : int32_t {};
enum class [[=vide::end_value(0)]] test_end_value_empty : uint32_t {};
enum class [[=vide::max_value(2)]] test_max_value : uint32_t {};
enum class [[=vide::max_value(0)]] test_max_value_zero : int32_t {};

enum class [[=vide::valid_if([](auto e) { return std::to_underlying(e) % 2 != 0; })]] test_valid_if_odd : int32_t {};

static_assert(vide::enum_domain::is_unbounded<test_unbounded>);
static_assert(vide::enum_domain::is_binary_serializable<test_unbounded>);
static_assert(!vide::enum_domain::is_unbounded<test_enumerators_contiguous>);
static_assert(!vide::enum_domain::is_unbounded<test_end_value>);
static_assert(!vide::enum_domain::is_unbounded<test_max_value>);
static_assert(!vide::enum_domain::is_unbounded<test_valid_if_odd>);
static_assert(!vide::enum_domain::is_binary_serializable<test_enumerators_contiguous>);

// --- Annotations on an enumerator ------------------------------------------------------------------------------------

enum class test_end_value_enumerator : int32_t {
	a,
	b,
	c,
	count [[=vide::end_value]],
};

enum class test_end_value_enumerator_only : uint32_t {
	count [[=vide::end_value]],
};

enum class test_max_value_enumerator : uint8_t {
	none,
	full [[=vide::max_value]] = 100,
};

static_assert(!vide::enum_domain::is_unbounded<test_end_value_enumerator>);
static_assert(!vide::enum_domain::is_unbounded<test_max_value_enumerator>);

// --- Specializations for enums that cannot be annotated --------------------------------------------------------------

enum class test_specialized_unbounded : int32_t {
	a,
};

enum class test_specialized_end_value : int32_t {
	a,
	b,
	count,
};

enum class test_specialized_valid_if : int32_t {};

enum class [[=vide::unbounded]] test_specialized_and_annotated : int32_t {};

} // namespace ------------------------------------------------------------------------------------------

template <>
constexpr inline auto vide::enum_domain_of<test_specialized_unbounded> = vide::unbounded;
template <>
constexpr inline auto vide::enum_domain_of<test_specialized_end_value> = vide::end_value(test_specialized_end_value::count);
template <>
constexpr inline auto vide::enum_domain_of<test_specialized_valid_if> = vide::valid_if([](test_specialized_valid_if e) {
	return std::to_underlying(e) % 2 == 0;
});
template <>
constexpr inline auto vide::enum_domain_of<test_specialized_and_annotated> = vide::unbounded;

namespace { // ------------------------------------------------------------------------------------------

static_assert(vide::enum_domain::is_unbounded<std::byte>);
static_assert(vide::enum_domain::is_binary_serializable<std::byte>);
static_assert(vide::enum_domain::is_unbounded<test_specialized_unbounded>);
static_assert(!vide::enum_domain::is_unbounded<test_specialized_end_value>);

// --- Ambiguous or misplaced: never unbounded, verify() does not compile ----------------------------------------------

enum class [[=vide::unbounded]] [[=vide::enumerators]] test_ambiguous_annotations : int32_t {};

enum class [[=vide::unbounded]] test_ambiguous_enum_and_enumerator : int32_t {
	count [[=vide::end_value]],
};

enum class test_ambiguous_enumerators : int32_t {
	last [[=vide::max_value]],
	count [[=vide::end_value]],
};

enum class [[=vide::end_value]] test_misplaced_marker : int32_t {};

enum class test_misplaced_domain : int32_t {
	a [[=vide::unbounded]],
};

static_assert(vide::detail::resolve_enum_domain<test_ambiguous_annotations>().source_count == 2);
static_assert(vide::detail::resolve_enum_domain<test_ambiguous_enum_and_enumerator>().sources == "[[=vide::unbounded]], count [[=vide::end_value]]");
static_assert(vide::detail::resolve_enum_domain<test_ambiguous_enumerators>().sources == "last [[=vide::max_value]], count [[=vide::end_value]]");
static_assert(vide::detail::resolve_enum_domain<test_specialized_and_annotated>().source_count == 2);
static_assert(vide::detail::resolve_enum_domain<test_misplaced_marker>().misplaced == "[[=vide::end_value]] on the enum");
static_assert(vide::detail::resolve_enum_domain<test_misplaced_domain>().misplaced == "[[=vide::unbounded]] on a");

static_assert(!vide::enum_domain::is_unbounded<test_ambiguous_annotations>);
static_assert(!vide::enum_domain::is_unbounded<test_specialized_and_annotated>);
static_assert(!vide::enum_domain::is_unbounded<test_misplaced_domain>);

} // namespace ------------------------------------------------------------------------------------------

/// enum_domain::verify() accepts each value; values are enumerators or underlying values
template <typename E>
void verify_accepts(auto... values) {
	([&] {
		const E value = static_cast<E>(values);
		CAPTURE(std::to_underlying(value));
		CHECK_NOTHROW(vide::enum_domain::verify(value));
	}(), ...);
}

/// enum_domain::verify() rejects each value
template <typename E>
void verify_rejects(auto... values) {
	([&] {
		const E value = static_cast<E>(values);
		CAPTURE(std::to_underlying(value));
		CHECK_THROWS_AS(vide::enum_domain::verify(value), vide::Exception);
	}(), ...);
}

TEST_CASE("enum domains") {
	SUBCASE("no domain") {
		verify_accepts<test_nospec_empty>(0, 42, -42, INT32_MIN, INT32_MAX);
		verify_accepts<test_nospec>(0, 1, 2);
		verify_rejects<test_nospec>(-1, 3, 42);
		verify_accepts<test_nospec_sparse>(1, 4);
		verify_rejects<test_nospec_sparse>(0, 2, 3, 5);
		verify_accepts<test_nospec_unrelated_annotation>(0);
		verify_rejects<test_nospec_unrelated_annotation>(1, 4);
	}

	SUBCASE("unbounded") {
		verify_accepts<test_unbounded>(0, 42, -42, INT32_MIN, INT32_MAX);
		verify_accepts<std::byte>(0, 255);
		verify_accepts<test_specialized_unbounded>(0, 42, -42);
	}

	SUBCASE("enumerators") {
		verify_accepts<test_enumerators_contiguous>(0, 1, 2);
		verify_rejects<test_enumerators_contiguous>(-1, 3, 42, -42);
		verify_accepts<test_enumerators_sparse>(-40, 0, 1, 4, 1000);
		verify_rejects<test_enumerators_sparse>(-41, -39, -1, 2, 3, 5, 999, 1001);
		verify_accepts<test_enumerators_unsigned>(3, 255);
		verify_rejects<test_enumerators_unsigned>(0, 2, 4, 254);
		verify_accepts<test_enumerators_char>('a', 'b');
		verify_rejects<test_enumerators_char>(0, 'c', -1);
	}

	SUBCASE("end_value") {
		verify_accepts<test_end_value>(0, 1, 2);
		verify_rejects<test_end_value>(-1, 3, 42, -42);
		verify_rejects<test_end_value_empty>(0, 1, static_cast<uint32_t>(-1));
		verify_accepts<test_end_value_enumerator>(0, 1, 2);
		verify_rejects<test_end_value_enumerator>(-1, 3, 42);
		verify_rejects<test_end_value_enumerator_only>(0, 1, static_cast<uint32_t>(-1));
		verify_accepts<test_specialized_end_value>(0, 1);
		verify_rejects<test_specialized_end_value>(-1, 2);
	}

	SUBCASE("max_value") {
		verify_accepts<test_max_value>(0, 1, 2);
		verify_rejects<test_max_value>(3, 42, static_cast<uint32_t>(-1));
		verify_accepts<test_max_value_zero>(0);  // max_value cannot specify an empty domain
		verify_rejects<test_max_value_zero>(-1, 1);
		verify_accepts<test_max_value_enumerator>(0, 1, 50, 100);
		verify_rejects<test_max_value_enumerator>(101, 255);
	}

	SUBCASE("valid_if") {
		verify_accepts<test_valid_if_odd>(-1, 1, 3);
		verify_rejects<test_valid_if_odd>(0, 2, 42, -42);
		verify_accepts<test_specialized_valid_if>(0, 2, -2);
		verify_rejects<test_specialized_valid_if>(1, -1);
	}
}

TEST_CASE("an enum outside its domain is named in the exception") {
	CHECK_THROWS_WITH_AS(vide::enum_domain::verify(test_valid_if_odd{2}),
			"Invalid '{anonymous}::test_valid_if_odd' enum value '2'. The value is outside the enum domain.", vide::Exception);
}

TEST_CASE_TEMPLATE("enum serialization", Ar, VIDE_ALL_ARCHIVES) {
	enum class Bounded : std::uint32_t {
		a,
		b,
		c,
		count [[=vide::end_value]],
	};

	enum class [[=vide::unbounded]] Unbounded : std::uint32_t {
		a,
		b,
		c,
	};

	enum class NoDomain : std::uint32_t {
		a,
		b,
	};

	SUBCASE("values in the set") { // A loaded enum starts as 0 (a), so b and c show a load happened
		check_roundtrip<Ar>(Bounded::a);
		check_roundtrip<Ar>(Bounded::b);
		check_roundtrip<Ar>(Bounded::c);
		check_roundtrip<Ar>(Unbounded{3});
		check_roundtrip<Ar>(NoDomain::b);
	}

	SUBCASE("a value outside the set throws on save") {
		CHECK_FALSE(saves<Ar>(Bounded{3}));
		CHECK_FALSE(saves<Ar>(NoDomain{2}));
	}

	SUBCASE("a value outside the set throws on load") {
		CHECK_THROWS_AS((std::ignore = load<Ar, Bounded>(save<Ar>(Unbounded{3}))), vide::Exception);
		CHECK_THROWS_AS((std::ignore = load<Ar, NoDomain>(save<Ar>(Unbounded{2}))), vide::Exception);
	}
}
