#define VIDE_STRICT_ENUM_DOMAIN 1

#include <vide/enum.hpp>

#include <cstddef>
#include <cstdint>
#include <tuple>
#include <utility>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"


namespace { // ------------------------------------------------------------------------------------------

enum class Sparse : int32_t {
	read = 1,
	write = 4,
};

enum class [[=vide::unbounded]] Flags : uint8_t {
	read = 1,
	write = 2,
};

static_assert(!vide::enum_domain::is_unbounded<Sparse>);
static_assert(!vide::enum_domain::is_binary_serializable<Sparse>);
static_assert(vide::enum_domain::is_unbounded<Flags>);
static_assert(vide::enum_domain::is_unbounded<std::byte>);

} // namespace ------------------------------------------------------------------------------------------

TEST_CASE("strict enum domains default to the enumerators") {
	CHECK_NOTHROW(vide::enum_domain::verify(Sparse::read));
	CHECK_NOTHROW(vide::enum_domain::verify(Sparse::write));
	CHECK_THROWS_AS(vide::enum_domain::verify(Sparse{0}), vide::Exception);
	CHECK_THROWS_AS(vide::enum_domain::verify(Sparse{2}), vide::Exception);
	CHECK_NOTHROW(vide::enum_domain::verify(Flags{3}));
}

TEST_CASE_TEMPLATE("strict enum serialization", Ar, VIDE_ALL_ARCHIVES) {
	check_roundtrip<Ar>(Sparse::write);
	CHECK_FALSE(saves<Ar>(Sparse{2}));
	CHECK_THROWS_AS((std::ignore = load<Ar, Sparse>(save<Ar>(std::int32_t{2}))), vide::Exception);
}
