#include <vide/exception.hpp>
#include <vide/types/std_tuple.hpp>
#include <vide/types/std_vector.hpp>

#include <cstddef>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t element_count = 100;

TEST_CASE_TEMPLATE("std::vector", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		const auto ints = random_container<std::vector<int>>(gen, element_count);
		check_roundtrip<Ar>(ints);
	}

	SUBCASE("bool") { // vector<bool> is bit packed, its own serializer
		const auto bools = random_container<std::vector<bool>>(gen, element_count);
		check_roundtrip<Ar>(bools);
	}

	SUBCASE("bool after the reserve budget is spent") {
		check_roundtrip<Ar>(std::tuple{ReserveBudgetSpender{}, random_container<std::vector<bool>>(gen, element_count)});
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			const auto structs = random_container<std::vector<S>>(gen, element_count);
			check_roundtrip<Ar>(structs);
		});
	}

	SUBCASE("past the reserve budget") {
		check_roundtrip<Ar, StructBulky>(random_container<std::vector<StructBulky>>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::vector<int>>(gen, element_count), random_container<std::vector<int>>(gen, 3));
		check_load_over<Ar>(random_container<std::vector<int>>(gen, 3), random_container<std::vector<int>>(gen, element_count));
		check_load_over<Ar, StructBulky>(random_container<std::vector<StructBulky>>(gen, element_count), random_container<std::vector<StructBulky>>(gen, 3));
	}

	SUBCASE("bool into a non-empty container") {
		check_load_over<Ar>(random_container<std::vector<bool>>(gen, element_count), random_container<std::vector<bool>>(gen, 3));
		check_load_over<Ar>(random_container<std::vector<bool>>(gen, 3), random_container<std::vector<bool>>(gen, element_count));
		check_load_over<Ar>(std::tuple{ReserveBudgetSpender{}, random_container<std::vector<bool>>(gen, element_count)},
				std::tuple{ReserveBudgetSpender{}, random_container<std::vector<bool>>(gen, 3)});
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::vector<int>{});
	}
}

TEST_CASE_TEMPLATE("std::vector with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	// Allocating for the claimed size up front would fail with std::bad_alloc, not at the end of the input
	const auto data = forged_size_data<Ar>(forged_size, StructInternalSerialize{1, 2});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::vector<StructInternalSerialize>>(data)), vide::Exception);
}
