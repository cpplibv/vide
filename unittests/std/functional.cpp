#include <vide/types/functional.hpp>

#include <compare>
#include <cstddef>
#include <functional>
#include <string>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/for_each_type.hpp"
#include "common/roundtrip.hpp"


/// Comparison and hash function objects, transparent and typed ones both
#define FUNCTION_OBJECTS \
		std::equal_to<int>, std::not_equal_to<int>, std::less<int>, std::less_equal<int>, std::greater<int>, \
		std::greater_equal<int>, std::equal_to<>, std::not_equal_to<>, std::less<>, std::less_equal<>, \
		std::greater<>, std::greater_equal<>, std::compare_three_way, std::ranges::equal_to, \
		std::ranges::not_equal_to, std::ranges::less, std::ranges::less_equal, std::ranges::greater, \
		std::ranges::greater_equal, std::hash<int>, std::hash<std::string>

struct Key {
	int id = 0;
};

/// Stateful hash; not empty, so its own member serializer is used
template <>
struct std::hash<Key> {
	std::size_t seed = 0;

	std::size_t operator()(const Key& key) const {
		return std::hash<int>{}(key.id) ^ seed;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("seed", seed);
	}
};

TEST_CASE_TEMPLATE("function objects", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("leave the values around them intact") {
		for_each_type<FUNCTION_OBJECTS>([]<typename F> {
			const auto [before, function, after] = roundtrip<Ar>(7, F{}, 11);
			CHECK_EQ(before, 7);
			CHECK_EQ(after, 11);
		});
	}

	SUBCASE("a stateful std::hash uses its own serializer") {
		CHECK_EQ(roundtrip<Ar>(std::hash<Key>{.seed = 42}).seed, 42);
	}
}

TEST_CASE_TEMPLATE("function objects store nothing in binary", Ar, VIDE_BINARY_ARCHIVES) {
	for_each_type<FUNCTION_OBJECTS>([]<typename F> {
		CHECK(save<Ar>(F{}).empty());
	});
}
