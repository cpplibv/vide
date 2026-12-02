#define VIDE_RELAXED_ENUM_DOMAIN 1

#include <vide/enum.hpp>
#include <vide/type/enum.hpp>

#include <cstdint>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"


namespace { // ------------------------------------------------------------------------------------------

enum class Sparse : int32_t {
	read = 1,
	write = 4,
};

enum class [[=vide::enumerators]] Mode : int32_t {
	read = 1,
	write = 4,
};

static_assert(vide::enum_domain::is_unbounded<Sparse>);
static_assert(vide::enum_domain::is_binary_serializable<Sparse>);
static_assert(!vide::enum_domain::is_unbounded<Mode>);

} // namespace ------------------------------------------------------------------------------------------

TEST_CASE("relaxed enum domains default to unbounded") {
	CHECK_NOTHROW(vide::enum_domain::verify(Sparse{0}));
	CHECK_NOTHROW(vide::enum_domain::verify(Sparse{2}));
	CHECK_THROWS_AS(vide::enum_domain::verify(Mode{2}), vide::Exception);
}

TEST_CASE_TEMPLATE("relaxed enum serialization", Ar, VIDE_ALL_ARCHIVES) {
	check_roundtrip<Ar>(Sparse{2});
	CHECK_FALSE(saves<Ar>(Mode{2}));
	CHECK_THROWS_AS((std::ignore = load<Ar, Mode>(save<Ar>(Sparse{2}))), vide::Exception);
}
