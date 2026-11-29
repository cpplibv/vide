// The configuration of this test alone: defined ahead of every vide header
#include <cstdint>
#define VIDE_SIZE_TYPE std::uint64_t

#include <vide/exception.hpp>
#include <vide/types/std_deque.hpp>
#include <vide/types/std_forward_list.hpp>
#include <vide/types/std_list.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <cstddef>
#include <deque>
#include <forward_list>
#include <limits>
#include <list>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


static_assert(sizeof(vide::size_type) == sizeof(std::uint64_t));

constexpr std::size_t element_count = 100;

/// The smallest count of T whose size in bytes wraps around std::size_t; to 0 for a power of two sizeof(T)
template <typename T>
constexpr std::size_t wrapping_count = std::numeric_limits<std::size_t>::max() / sizeof(T) + 1;

/// Wrapped around, the bytes of the claimed size would pass the checks, then the container would allocate for the
/// claimed count
template <typename Ar, typename Container>
void check_wrapping_size_throws() {
	using T = typename Container::value_type;
	const auto data = forged_size_data<Ar>(wrapping_count<T>, T{});
	CHECK_THROWS_AS((std::ignore = load<Ar, Container>(data)), vide::Exception);
}

TEST_CASE_TEMPLATE("64 bit VIDE_SIZE_TYPE", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("containers round trip") {
		check_roundtrip<Ar>(random_container<std::vector<int>>(gen, element_count));
		check_roundtrip<Ar>(random_container<std::list<StructInternalSerialize>>(gen, element_count));
		check_roundtrip<Ar>(random_basic_string<wchar_t>(gen));
	}

	SUBCASE("forged sizes whose bytes wrap around, loaded in one block") {
		check_wrapping_size_throws<Ar, std::vector<int>>();
		check_wrapping_size_throws<Ar, std::wstring>();
		check_wrapping_size_throws<Ar, std::u16string>();
	}

	SUBCASE("forged sizes whose bytes wrap around, loaded element by element") {
		check_wrapping_size_throws<Ar, std::vector<StructInternalSerialize>>();
		check_wrapping_size_throws<Ar, std::deque<StructInternalSerialize>>();
		check_wrapping_size_throws<Ar, std::list<StructInternalSerialize>>();
		check_wrapping_size_throws<Ar, std::forward_list<StructInternalSerialize>>();
	}
}

TEST_CASE_TEMPLATE("64 bit VIDE_SIZE_TYPE size checks", Ar, VIDE_BINARY_ARCHIVES) {
	std::istringstream is(save<Ar>(std::uint64_t{0}));
	typename Ar::input ar(is);

	SUBCASE("claim_reserve_budget") {
		CHECK_EQ(ar.template claim_reserve_budget<std::uint64_t>(wrapping_count<std::uint64_t>), ar.unread_bytes() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER / sizeof(std::uint64_t));
		CHECK_EQ(ar.template claim_reserve_budget<std::uint64_t>(1), 0);
	}

	SUBCASE("validate_read_size") {
		CHECK_THROWS_WITH_AS(ar.template validate_read_size<std::uint64_t>(wrapping_count<std::uint64_t>),
				"Read size validation of 2305843009213693952 elements of 8 bytes failed.", vide::Exception);
		CHECK_THROWS_WITH_AS(ar.template validate_read_size<std::uint64_t>(2), "Read size validation of 16 bytes failed.", vide::Exception);
	}
}
