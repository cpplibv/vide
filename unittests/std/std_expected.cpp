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
