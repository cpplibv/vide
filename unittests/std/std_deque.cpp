#include <vide/exception.hpp>
#include <vide/types/std_deque.hpp>

#include <cstddef>
#include <deque>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t element_count = 100;

TEST_CASE_TEMPLATE("std::deque", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_roundtrip<Ar>(random_container<std::deque<int>>(gen, element_count));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::deque<S>>(gen, element_count));
		});
	}

	SUBCASE("past the reserve budget") {
		check_roundtrip<Ar, StructBulky>(random_container<std::deque<StructBulky>>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::deque<int>>(gen, element_count), random_container<std::deque<int>>(gen, 3));
		check_load_over<Ar>(random_container<std::deque<int>>(gen, 3), random_container<std::deque<int>>(gen, element_count));
		check_load_over<Ar, StructBulky>(random_container<std::deque<StructBulky>>(gen, element_count), random_container<std::deque<StructBulky>>(gen, 3));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::deque<int>{});
	}
}

TEST_CASE_TEMPLATE("std::deque with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	// Allocating for the claimed size up front would fail with std::bad_alloc, not at the end of the input
	const auto data = forged_size_data<Ar>(forged_size, StructInternalSerialize{1, 2});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::deque<StructInternalSerialize>>(data)), vide::Exception);
}
