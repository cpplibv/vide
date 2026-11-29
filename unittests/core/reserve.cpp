#include <vide/details/reserve.hpp>

#include <cstddef>
#include <deque>
#include <flat_map>
#include <flat_set>
#include <functional>
#include <map>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

#include <doctest/doctest.h>


constexpr std::size_t reserved_size = 100;

static_assert(vide::util::reservable<std::vector<int>>);
static_assert(vide::util::reservable<std::unordered_map<int, int>>);
static_assert(vide::util::reservable<std::flat_set<int>>);
static_assert(vide::util::reservable<std::flat_multiset<int>>);
static_assert(vide::util::reservable<std::flat_map<int, int>>);
static_assert(vide::util::reservable<std::flat_multimap<int, int>>);

static_assert(!vide::util::reservable<std::deque<int>>);
static_assert(!vide::util::reservable<std::set<int>>);
static_assert(!vide::util::reservable<std::map<int, int>>);
// A flat adaptor needs reserve() on every container it wraps
static_assert(!vide::util::reservable<std::flat_set<int, std::less<int>, std::deque<int>>>);
static_assert(!vide::util::reservable<std::flat_map<int, int, std::less<int>, std::vector<int>, std::deque<int>>>);
static_assert(!vide::util::reservable<std::flat_map<int, int, std::less<int>, std::deque<int>, std::vector<int>>>);

TEST_CASE("util::reserve") {
	SUBCASE("own reserve()") {
		std::vector<int> vector{3, 1, 2};
		vide::util::reserve(vector, reserved_size);
		CHECK_EQ(vector, std::vector<int>{3, 1, 2});
		CHECK_GE(vector.capacity(), reserved_size);
	}

	SUBCASE("std::flat_set keeps its keys") {
		std::flat_set<int> set(std::sorted_unique, {1, 2, 3});
		vide::util::reserve(set, reserved_size);
		CHECK_EQ(set, std::flat_set<int>(std::sorted_unique, {1, 2, 3}));
		CHECK_GE(std::move(set).extract().capacity(), reserved_size);
	}

	SUBCASE("std::flat_map keeps its entries") {
		std::flat_map<int, int> map(std::sorted_unique, {{1, 10}, {2, 20}, {3, 30}});
		vide::util::reserve(map, reserved_size);
		CHECK_EQ(map, std::flat_map<int, int>(std::sorted_unique, {{1, 10}, {2, 20}, {3, 30}}));
		const auto containers = std::move(map).extract();
		CHECK_GE(containers.keys.capacity(), reserved_size);
		CHECK_GE(containers.values.capacity(), reserved_size);
	}
}
