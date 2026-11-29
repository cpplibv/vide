#include <vide/types/std_array.hpp>
#include <vide/types/std_string.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/sample_structs.hpp"


template <typename T, std::size_t N>
std::array<T, N> random_array(std::mt19937& gen) {
	std::array<T, N> values;
	std::ranges::generate(values, [&] { return random_value<T>(gen); });
	return values;
}

TEST_CASE_TEMPLATE("std::array", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_roundtrip<Ar>(random_array<int, 100>(gen));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_array<S, 100>(gen));
		});
	}

	SUBCASE("into an array holding other values") {
		check_load_over<Ar>(std::array<int, 3>{1, 2, 3}, std::array<int, 3>{4, 5, 6});
		check_load_over<Ar>(std::array<std::string, 2>{"a", "b"}, std::array<std::string, 2>{"long previous", "values"});
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::array<int, 0>{});
		check_roundtrip<Ar>(std::array<StructInternalSerialize, 0>{});
	}
}
