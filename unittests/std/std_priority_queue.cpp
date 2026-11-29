#include <vide/types/std_queue.hpp>

#include <cstddef>
#include <queue>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"
#include "common/serialization_calls.hpp"


constexpr std::size_t element_count = 100;

/// Elements in pop order; std::priority_queue has no operator==
template <typename T, typename C, typename Comp>
std::vector<T> drain(std::priority_queue<T, C, Comp> queue) {
	std::vector<T> elements;
	for (; !queue.empty(); queue.pop())
		elements.push_back(queue.top());
	return elements;
}

template <typename Ar, typename T, typename C, typename Comp>
void check_priority_queue_roundtrip(const std::priority_queue<T, C, Comp>& queue) {
	const CallLog calls;
	const auto loaded = roundtrip<Ar>(queue);
	CHECK_EQ(drain(loaded), drain(queue));
	check_once_each(calls, queue);
}

TEST_CASE_TEMPLATE("std::priority_queue", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("arithmetic") {
		check_priority_queue_roundtrip<Ar>(random_container<std::priority_queue<int>>(gen, element_count));
	}

	SUBCASE("structs") {
		for_each_sample_struct([&]<typename S> {
			check_priority_queue_roundtrip<Ar>(random_container<std::priority_queue<S>>(gen, element_count));
		});
	}

	SUBCASE("empty") {
		check_priority_queue_roundtrip<Ar>(std::priority_queue<int>{});
	}

	SUBCASE("stored as its container with an empty comparator") {
		const auto queue = random_container<std::priority_queue<int>>(gen, element_count);
		CHECK_EQ(save<Ar>(queue), save<Ar>(adapter_container(queue)));
		CHECK_EQ(drain(roundtrip_as<Ar, std::priority_queue<int>>(adapter_container(queue))), drain(queue));
	}
}

/// Stateful comparator; a value initialized one orders the other way, so a skipped load shows in the pop order
struct Ordering {
	bool descending = false;

	constexpr bool operator()(int lhs, int rhs) const {
		return descending ? rhs < lhs : lhs < rhs;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("descending", descending);
	}
};

using OrderedQueue = std::priority_queue<int, std::vector<int>, Ordering>;

TEST_CASE_TEMPLATE("std::priority_queue with a stateful comparator", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();
	const OrderedQueue queue(Ordering{.descending = true}, random_container<std::vector<int>>(gen, element_count));

	const CallLog calls;
	CHECK_EQ(drain(roundtrip<Ar>(queue)), drain(queue));
	calls.check<Ordering>(1);
}

TEST_CASE("std::priority_queue stores a stateful comparator in its own node") {
	const std::string json = save<JSONArchives>(OrderedQueue(Ordering{.descending = true}, std::vector{1, 2}));
	CHECK(json.contains(R"("comparator": {)"));
	CHECK(json.contains(R"("descending": true)"));
	CHECK(json.contains(R"("container": [)"));
}
