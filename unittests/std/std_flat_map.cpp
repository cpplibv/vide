#include <vide/types/memory.hpp>
#include <vide/types/std_flat_map.hpp>
#include <vide/types/std_map.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <flat_map>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t element_count = 100;

/// Without reserve(): loads element by element
template <typename K, typename V>
using deque_flat_map = std::flat_map<K, V, std::less<K>, std::deque<K>, std::deque<V>>;

// Expected values go through sorted_unique / sorted_equivalent on purpose: brace initialization instantiates the
// bulk sort, a large compile time cost

TEST_CASE_TEMPLATE("std::flat_map", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic and string keys") {
		check_roundtrip<Ar>(random_container<std::flat_map<std::string, int>>(gen, element_count));
		check_roundtrip<Ar>(random_container<std::flat_map<std::int8_t, int>>(gen, element_count));
		check_roundtrip<Ar>(random_container<std::flat_map<std::uint32_t, int>>(gen, element_count));
	}

	SUBCASE("struct keys") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::flat_map<S, int>>(gen, element_count));
		});
	}

	SUBCASE("struct values") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::flat_map<int, S>>(gen, element_count));
		});
	}

	SUBCASE("nested containers") {
		std::flat_map<std::size_t, std::vector<StructInternalSerialize>> nested;
		for (std::size_t i = 0; i < 10; ++i)
			nested[random_value<std::size_t>(gen)] = random_container<std::vector<StructInternalSerialize>>(gen, element_count);
		check_roundtrip<Ar>(nested);
	}

	SUBCASE("smart pointer values") {
		std::flat_map<int, std::unique_ptr<int>> unique;
		std::flat_map<int, std::shared_ptr<int>> shared;
		for (std::size_t i = 0; i < element_count; ++i) {
			unique.emplace(random_value<int>(gen), std::make_unique<int>(random_value<int>(gen)));
			shared.emplace(random_value<int>(gen), std::make_shared<int>(random_value<int>(gen)));
		}

		const auto [loaded_unique, loaded_shared] = roundtrip<Ar>(unique, shared);
		const auto same_pointees = [](const auto& a, const auto& b) {
			return std::ranges::equal(a, b, [](const auto& x, const auto& y) { return x.first == y.first && *x.second == *y.second; });
		};
		CHECK(same_pointees(loaded_unique, unique));
		CHECK(same_pointees(loaded_shared, shared));
	}

	SUBCASE("reserves up front") {
		// Grown one element at a time, the containers would end up with a capacity of 128
		std::flat_map<int, int> saved;
		for (int key = 0; key < static_cast<int>(element_count); ++key)
			saved.emplace(key, random_value<int>(gen));
		auto containers = load<Ar, std::flat_map<int, int>>(save<Ar>(saved)).extract();
		CHECK_EQ(containers.keys.capacity(), element_count);
		CHECK_EQ(containers.values.capacity(), element_count);
	}

	SUBCASE("containers without reserve") {
		check_roundtrip<Ar>(random_container<deque_flat_map<int, int>>(gen, element_count));
		check_roundtrip<Ar>(random_container<deque_flat_map<std::string, StructInternalSerialize>>(gen, element_count));
	}

	SUBCASE("past the reserve budget") {
		check_roundtrip<Ar, StructBulky>(random_container<std::flat_map<int, StructBulky>>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::flat_map<int, int>>(gen, element_count), random_container<std::flat_map<int, int>>(gen, 3));
		check_load_over<Ar>(random_container<std::flat_map<int, int>>(gen, 3), random_container<std::flat_map<int, int>>(gen, element_count));
		check_load_over<Ar>(random_container<deque_flat_map<int, int>>(gen, element_count), random_container<deque_flat_map<int, int>>(gen, 3));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::flat_map<int, int>{});
	}

	SUBCASE("out of order input") {
		// Same format as std::flat_map, saved in descending key order
		CHECK_EQ((roundtrip_as<Ar, std::flat_map<int, int>>(
				std::map<int, int, std::greater<>>{{3, 30}, {1, 10}, {4, 40}, {2, 20}})),
				std::flat_map<int, int>(std::sorted_unique, {{1, 10}, {2, 20}, {3, 30}, {4, 40}}));
	}

	SUBCASE("duplicate keys") {
		// Using the multi-container counterpart to force duplicate keys into the archive
		using Unique = std::flat_map<int, int>;
		using Multi = std::flat_multimap<int, int>;
		CHECK_EQ((roundtrip_as<Ar, Unique>(
				Multi(std::sorted_equivalent, {{0, 42}, {1, 42}, {2, 42}}))),
				Unique(std::sorted_unique, {{0, 42}, {1, 42}, {2, 42}}));
		CHECK_THROWS_AS((std::ignore = roundtrip_as<Ar, Unique>(
				Multi(std::sorted_equivalent, {{0, 42}, {1, 42}, {1, 43}, {2, 42}}))),
				vide::Exception);
	}
}

TEST_CASE_TEMPLATE("std::flat_multimap", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("duplicate keys") {
		check_roundtrip<Ar>(random_with_duplicates<std::flat_multimap<std::string, int>>(gen, element_count));
		check_roundtrip<Ar>(random_with_duplicates<std::flat_multimap<std::int8_t, int>>(gen, element_count));
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_with_duplicates<std::flat_multimap<S, int>>(gen, element_count));
			check_roundtrip<Ar>(random_with_duplicates<std::flat_multimap<std::int8_t, S>>(gen, element_count));
		});
	}

	SUBCASE("equal keys keep their order") { // the mapped value tells equal keys apart
		std::flat_multimap<int, int> ordered;
		for (int value = 1; value <= 9; ++value)
			ordered.emplace(10, value);
		check_roundtrip<Ar>(ordered);
	}

	SUBCASE("out of order input") {
		CHECK_EQ((roundtrip_as<Ar, std::flat_multimap<int, int>>(
				std::multimap<int, int, std::greater<>>{{3, 30}, {1, 10}, {4, 40}, {1, 11}, {2, 20}})),
				std::flat_multimap<int, int>(std::sorted_equivalent, {{1, 10}, {1, 11}, {2, 20}, {3, 30}, {4, 40}}));

		// Saved as (20, 1), (20, 2), (20, 3), (10, 1), ...; equal keys keep their order
		std::multimap<int, int, std::greater<>> descending;
		for (int value = 1; value <= 3; ++value) {
			descending.emplace(10, value);
			descending.emplace(20, value);
		}
		const auto loaded = roundtrip_as<Ar, std::flat_multimap<int, int>>(descending);
		CHECK(std::ranges::equal(loaded, std::vector<std::pair<int, int>>{{10, 1}, {10, 2}, {10, 3}, {20, 1}, {20, 2}, {20, 3}}));
	}

	SUBCASE("containers without reserve") {
		using deque_flat_multimap = std::flat_multimap<int, int, std::less<int>, std::deque<int>, std::deque<int>>;
		check_roundtrip<Ar>(random_with_duplicates<deque_flat_multimap>(gen, element_count));
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::flat_multimap<int, int>>(gen, element_count), random_container<std::flat_multimap<int, int>>(gen, 3));
		check_load_over<Ar>(random_container<std::flat_multimap<int, int>>(gen, 3), random_container<std::flat_multimap<int, int>>(gen, element_count));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::flat_multimap<int, int>{});
	}
}

TEST_CASE_TEMPLATE("std::flat_map with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	// Allocating for the claimed size up front would fail with std::bad_alloc, not at the end of the input.
	// The two ints of the struct are one key and its value
	const auto data = forged_size_data<Ar>(forged_size, StructInternalSerialize{1, 2});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::flat_map<int, int>>(data)), vide::Exception);
	CHECK_THROWS_AS((std::ignore = load<Ar, std::flat_multimap<int, int>>(data)), vide::Exception);
}
