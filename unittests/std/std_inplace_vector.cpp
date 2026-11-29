#include <vide/exception.hpp>
#include <vide/types/std_inplace_vector.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <cstddef>
#include <inplace_vector>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t capacity = 100;

TEST_CASE_TEMPLATE("std::inplace_vector", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_roundtrip<Ar>(random_container<std::inplace_vector<int, capacity>>(gen, capacity));
		check_roundtrip<Ar>(random_container<std::inplace_vector<int, capacity>>(gen, capacity / 2));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::inplace_vector<S, capacity>>(gen, capacity));
			check_roundtrip<Ar>(random_container<std::inplace_vector<S, capacity>>(gen, capacity / 2));
		});
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::inplace_vector<int, capacity>>(gen, capacity), random_container<std::inplace_vector<int, capacity>>(gen, 3));
		check_load_over<Ar>(random_container<std::inplace_vector<int, capacity>>(gen, 3), random_container<std::inplace_vector<int, capacity>>(gen, capacity));
		check_load_over<Ar>(std::inplace_vector<std::string, 3>{"a"}, std::inplace_vector<std::string, 3>{"long previous", "values", "here"});
		check_load_over<Ar>(std::inplace_vector<std::string, 3>{"a", "b", "c"}, std::inplace_vector<std::string, 3>{"previous"});
	}

	SUBCASE("same data as std::vector") {
		const auto values = random_container<std::vector<int>>(gen, capacity);
		CHECK_EQ((roundtrip_as<Ar, std::inplace_vector<int, capacity>>(values)), std::inplace_vector<int, capacity>(values.begin(), values.end()));
		CHECK_EQ((roundtrip_as<Ar, std::vector<int>>(std::inplace_vector<int, capacity>(values.begin(), values.end()))), values);
	}

	SUBCASE("more elements than the capacity") {
		CHECK_THROWS_WITH_AS((std::ignore = roundtrip_as<Ar, std::inplace_vector<int, 3>>(std::vector<int>{1, 2, 3, 4})),
				"Invalid std::inplace_vector data: 4 elements exceed its capacity of 3.", vide::Exception);
		CHECK_THROWS_AS((std::ignore = roundtrip_as<Ar, std::inplace_vector<std::string, 3>>(std::vector<std::string>{"a", "b", "c", "d"})), vide::Exception);
		CHECK_THROWS_AS((std::ignore = roundtrip_as<Ar, std::inplace_vector<int, 0>>(std::vector<int>{1})), vide::Exception);
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::inplace_vector<int, capacity>{});
		check_roundtrip<Ar>(std::inplace_vector<int, 0>{});
		check_roundtrip<Ar>(std::inplace_vector<StructInternalSerialize, 0>{});
	}
}
