#include <vide/types/std_flat_set.hpp>
#include <vide/types/std_set.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <flat_set>
#include <functional>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/order_checker.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t element_count = 100;

/// Without reserve(): loads element by element
template <typename K>
using deque_flat_set = std::flat_set<K, std::less<K>, std::deque<K>>;

// Expected values go through sorted_unique / sorted_equivalent on purpose: brace initialization instantiates the
// bulk sort, a large compile time cost

TEST_CASE_TEMPLATE("std::flat_set", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic and string keys") {
		check_roundtrip<Ar>(random_container<std::flat_set<std::string>>(gen, element_count));
		check_roundtrip<Ar>(random_container<std::flat_set<std::int8_t>>(gen, element_count));
		check_roundtrip<Ar>(random_container<std::flat_set<std::uint32_t>>(gen, element_count));
	}

	SUBCASE("struct keys") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::flat_set<S>>(gen, element_count));
		});
	}

	SUBCASE("nested containers") {
		std::flat_set<std::vector<StructInternalSerialize>> nested;
		for (std::size_t i = 0; i < 10; ++i)
			nested.insert(random_container<std::vector<StructInternalSerialize>>(gen, element_count));
		check_roundtrip<Ar>(nested);
	}

	SUBCASE("reserves up front") {
		// Grown one element at a time, the container would end up with a capacity of 128
		std::flat_set<int> saved;
		for (int key = 0; key < static_cast<int>(element_count); ++key)
			saved.insert(key);
		CHECK_EQ(load<Ar, std::flat_set<int>>(save<Ar>(saved)).extract().capacity(), element_count);
	}

	SUBCASE("containers without reserve") {
		check_roundtrip<Ar>(random_container<deque_flat_set<int>>(gen, element_count));
		check_roundtrip<Ar, StructInternalSerialize>(random_container<deque_flat_set<StructInternalSerialize>>(gen, element_count));
	}

	SUBCASE("past the reserve budget") {
		check_roundtrip<Ar, StructBulky>(random_container<std::flat_set<StructBulky>>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::flat_set<int>>(gen, element_count), random_container<std::flat_set<int>>(gen, 3));
		check_load_over<Ar>(random_container<std::flat_set<int>>(gen, 3), random_container<std::flat_set<int>>(gen, element_count));
		check_load_over<Ar>(random_container<deque_flat_set<int>>(gen, element_count), random_container<deque_flat_set<int>>(gen, 3));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::flat_set<int>{});
	}

	SUBCASE("out of order input") {
		// Same format as std::flat_set, saved in descending order
		CHECK_EQ((roundtrip_as<Ar, std::flat_set<int>>(
				std::set<int, std::greater<>>{3, 1, 4, 5, 9, 2, 6})),
				std::flat_set<int>(std::sorted_unique, {1, 2, 3, 4, 5, 6, 9}));
	}

	SUBCASE("duplicate keys") {
		// Using the multi-container counterpart to force duplicate keys into the archive
		using Unique = std::flat_set<int>;
		using Multi = std::flat_multiset<int>;
		CHECK_EQ((roundtrip_as<Ar, Unique>(
				Multi(std::sorted_equivalent, {0, 1, 2}))),
				Unique(std::sorted_unique, {0, 1, 2}));
		CHECK_THROWS_AS((std::ignore = roundtrip_as<Ar, Unique>(
				Multi(std::sorted_equivalent, {0, 0, 1, 2}))),
				vide::Exception);
	}
}

TEST_CASE_TEMPLATE("std::flat_multiset", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("duplicate keys") {
		check_roundtrip<Ar>(random_with_duplicates<std::flat_multiset<std::string>>(gen, element_count));
		check_roundtrip<Ar>(random_with_duplicates<std::flat_multiset<std::int8_t>>(gen, element_count));
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_with_duplicates<std::flat_multiset<S>>(gen, element_count));
		});
	}

	SUBCASE("equal keys keep their order") {
		std::flat_multiset<OrderChecker> ordered;
		for (int value = 1; value <= 9; ++value)
			ordered.emplace(10, value);
		check_roundtrip<Ar>(ordered);
	}

	SUBCASE("out of order input") {
		CHECK_EQ((roundtrip_as<Ar, std::flat_multiset<int>>(
				std::multiset<int, std::greater<>>{3, 1, 4, 1, 5, 9, 2, 6, 5})),
				std::flat_multiset<int>(std::sorted_equivalent, {1, 1, 2, 3, 4, 5, 5, 6, 9}));

		// Saved as (20, 1), (20, 2), (20, 3), (10, 1), ...; equal keys keep their order
		std::multiset<OrderChecker, std::greater<>> descending;
		for (int value = 1; value <= 3; ++value) {
			descending.emplace(10, value);
			descending.emplace(20, value);
		}
		const auto loaded = roundtrip_as<Ar, std::flat_multiset<OrderChecker>>(descending);
		CHECK(std::ranges::equal(loaded, std::vector<OrderChecker>{{10, 1}, {10, 2}, {10, 3}, {20, 1}, {20, 2}, {20, 3}}));
	}

	SUBCASE("containers without reserve") {
		check_roundtrip<Ar>(random_with_duplicates<std::flat_multiset<int, std::less<int>, std::deque<int>>>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::flat_multiset<int>>(gen, element_count), random_container<std::flat_multiset<int>>(gen, 3));
		check_load_over<Ar>(random_container<std::flat_multiset<int>>(gen, 3), random_container<std::flat_multiset<int>>(gen, element_count));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::flat_multiset<int>{});
	}
}

TEST_CASE_TEMPLATE("std::flat_set with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	// Allocating for the claimed size up front would fail with std::bad_alloc, not at the end of the input
	const auto data = forged_size_data<Ar>(forged_size, StructInternalSerialize{1, 2});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::flat_set<StructInternalSerialize>>(data)), vide::Exception);
	CHECK_THROWS_AS((std::ignore = load<Ar, std::flat_multiset<StructInternalSerialize>>(data)), vide::Exception);
}
