#include <vide/exception.hpp>
#include <vide/types/std_valarray.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <tuple>
#include <valarray>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


constexpr std::size_t element_count = 100;

template <typename T>
std::valarray<T> random_valarray(std::mt19937& gen) {
	const auto elements = random_container<std::vector<T>>(gen, element_count);
	return std::valarray<T>(elements.data(), elements.size());
}

/// std::valarray == compares element-wise
template <typename T>
bool same_elements(const std::valarray<T>& a, const std::valarray<T>& b) {
	return a.size() == b.size() && std::equal(std::begin(a), std::end(a), std::begin(b));
}

template <typename Ar, typename... Instrumented, typename T>
void check_valarray_roundtrip(const std::valarray<T>& values) {
	const CallLog calls;
	CHECK(same_elements(roundtrip<Ar>(values), values));
	check_once_each<Instrumented...>(calls, values);
}

template <typename Ar, typename... Instrumented, typename T>
void check_valarray_load_over(const std::valarray<T>& values, std::valarray<T> previous) {
	const CallLog calls;
	load_into<Ar>(save<Ar>(values), previous);
	CHECK(same_elements(previous, values));
	check_once_each<Instrumented...>(calls, values);
}

TEST_CASE_TEMPLATE("std::valarray", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_valarray_roundtrip<Ar>(random_valarray<int>(gen));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_valarray_roundtrip<Ar>(random_valarray<S>(gen));
		});
	}

	SUBCASE("past the reserve budget") {
		check_valarray_roundtrip<Ar, StructBulky>(random_valarray<StructBulky>(gen));
	}

	SUBCASE("into a non-empty valarray") {
		check_valarray_load_over<Ar>(random_valarray<int>(gen), std::valarray<int>(7, 3));
		check_valarray_load_over<Ar>(std::valarray<int>(7, 3), random_valarray<int>(gen));
		check_valarray_load_over<Ar, StructBulky>(random_valarray<StructBulky>(gen), std::valarray<StructBulky>(StructBulky{1, 2}, 3));
	}

	SUBCASE("empty") {
		check_valarray_roundtrip<Ar>(std::valarray<int>{});
	}
}

TEST_CASE_TEMPLATE("std::valarray with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	// Allocating for the claimed size up front would fail with std::bad_alloc, not at the end of the input
	const auto data = forged_size_data<Ar>(forged_size, StructInternalSerialize{1, 2});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::valarray<StructInternalSerialize>>(data)), vide::Exception);
}
