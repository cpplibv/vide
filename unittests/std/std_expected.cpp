#include <vide/types/std_expected.hpp>
#include <vide/types/std_optional.hpp>
#include <vide/types/std_string.hpp>

#include <expected>
#include <optional>
#include <string>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


TEST_CASE_TEMPLATE("std::expected", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("value") {
		check_roundtrip<Ar>(std::expected<int, std::string>{random_value<int>(gen)});
		check_roundtrip<Ar>(std::expected<std::string, int>{random_value<std::string>(gen)});
		check_roundtrip<Ar>(std::expected<std::optional<long>, int>{random_value<long>(gen)});
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(std::expected<S, StructInternalSplit>{random_value<S>(gen)});
		});
	}

	SUBCASE("error") {
		check_roundtrip<Ar>(std::expected<int, std::string>{std::unexpect, random_value<std::string>(gen)});
		check_roundtrip<Ar>(std::expected<std::string, int>{std::unexpect, random_value<int>(gen)});
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(std::expected<StructInternalSplit, S>{std::unexpect, random_value<S>(gen)});
		});
	}

	SUBCASE("void value") {
		check_roundtrip<Ar>(std::expected<void, int>{});
		check_roundtrip<Ar>(std::expected<void, StructInternalSplit>{});
	}

	SUBCASE("void error") {
		check_roundtrip<Ar>(std::expected<void, int>{std::unexpect, random_value<int>(gen)});
		check_roundtrip<Ar>(std::expected<void, std::string>{std::unexpect, random_value<std::string>(gen)});
		check_roundtrip<Ar>(std::expected<void, StructInternalSplit>{std::unexpect, random_value<StructInternalSplit>(gen)});
	}

	SUBCASE("loading replaces the held alternative") {
		auto loaded = std::expected<int, std::string>{1};
		load_into<Ar>(save<Ar>(std::expected<int, std::string>{std::unexpect, "failed"}), loaded);
		CHECK(loaded == std::expected<int, std::string>{std::unexpect, "failed"});

		load_into<Ar>(save<Ar>(std::expected<int, std::string>{2}), loaded);
		CHECK(loaded == std::expected<int, std::string>{2});

		auto loaded_void = std::expected<void, int>{std::unexpect, 1};
		load_into<Ar>(save<Ar>(std::expected<void, int>{}), loaded_void);
		CHECK(loaded_void.has_value());
	}
}

TEST_CASE_TEMPLATE("std::unexpected", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("roundtrip") {
		check_load_over<Ar>(std::unexpected{1}, std::unexpected{2});
		check_load_over<Ar>(std::unexpected{std::string("failed")}, std::unexpected{std::string("other, longer error")});
		check_load_over<Ar>(std::unexpected{std::string()}, std::unexpected{std::string("other")});
		check_load_over<Ar>(std::unexpected{std::optional<long>{3}}, std::unexpected{std::optional<long>{}});
		for_each_sample_struct([&]<typename S> {
			check_load_over<Ar>(std::unexpected{random_value<S>(gen)}, std::unexpected{random_value<S>(gen)});
		});
	}

	SUBCASE("stored as its error") {
		CHECK_EQ(save<Ar>(std::unexpected{5}), save<Ar>(5));
		CHECK_EQ(save<Ar>(std::unexpected{std::string("failed")}), save<Ar>(std::string("failed")));
	}
}
