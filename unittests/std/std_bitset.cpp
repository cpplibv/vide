#include <vide/exception.hpp>
#include <vide/types/std_bitset.hpp>

#include <bitset>
#include <cstddef>
#include <string>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"


template <std::size_t N>
std::bitset<N> random_bitset(std::mt19937& gen) {
	return std::bitset<N>(random_binary_string<N>(gen));
}

TEST_CASE_TEMPLATE("std::bitset", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("sizes around the word boundaries") {
		check_roundtrip<Ar>(random_bitset<32>(gen));
		check_roundtrip<Ar>(random_bitset<65>(gen));
		check_roundtrip<Ar>(random_bitset<256>(gen));
		check_roundtrip<Ar>(random_bitset<512>(gen));
	}

	SUBCASE("all clear and all set") { // Loading starts from all clear, so all set shows a skipped load too
		check_roundtrip<Ar>(std::bitset<32>{});
		check_roundtrip<Ar>(std::bitset<32>{}.set());
		check_roundtrip<Ar>(std::bitset<65>{}.set());
	}
}

TEST_CASE("std::bitset text data that is not a bit string") {
	// "type": 2 selects the string representation
	CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, std::bitset<3>>(R"({"value0": {"type": 2, "data": "01x"}})")),
			"Invalid bitset data string", vide::Exception);
}

TEST_CASE("std::bitset text data") {
	SUBCASE("ulong data wider than 32 bits") { // Saved where unsigned long is 64 bits wide, loaded anywhere
		CHECK_EQ(load<JSONArchives, std::bitset<64>>(R"({"value0": {"type": 0, "data": 1099511627776}})"), std::bitset<64>{1ull << 40});
	}

	SUBCASE("a set bit past the size of the bitset") {
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, std::bitset<8>>(R"({"value0": {"type": 0, "data": 256}})")),
				"Invalid bitset data: a set bit past the 8 bits of the bitset.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, std::bitset<40>>(R"({"value0": {"type": 1, "data": 1099511627776}})")),
				"Invalid bitset data: a set bit past the 40 bits of the bitset.", vide::Exception);
	}

	SUBCASE("a bit string of another length") {
		const std::string bits(64, '1');
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, std::bitset<65>>(R"({"value0": {"type": 2, "data": ")" + bits + R"("}})")),
				"Invalid bitset data string of 64 characters for a bitset of 65 bits.", vide::Exception);
	}
}
