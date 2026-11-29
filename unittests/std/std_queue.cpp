#include <vide/types/std_queue.hpp>

#include <cstddef>
#include <queue>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"
#include "common/serialization_calls.hpp"


constexpr std::size_t element_count = 100;

TEST_CASE_TEMPLATE("std::queue", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_roundtrip<Ar>(random_container<std::queue<int>>(gen, element_count));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_container<std::queue<S>>(gen, element_count));
		});
	}

	SUBCASE("into a non-empty container") {
		check_load_over<Ar>(random_container<std::queue<int>>(gen, element_count), random_container<std::queue<int>>(gen, 3));
		check_load_over<Ar>(random_container<std::queue<int>>(gen, 3), random_container<std::queue<int>>(gen, element_count));
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::queue<int>{});
	}

	SUBCASE("stored as its container") {
		const auto queue = random_container<std::queue<int>>(gen, element_count);
		CHECK_EQ(save<Ar>(queue), save<Ar>(adapter_container(queue)));
		CHECK_EQ(roundtrip_as<Ar, std::queue<int>>(adapter_container(queue)), queue);
	}
}
