#define VIDE_STRICT_ENUM_DOMAIN 1

#include <vide/enum.hpp>
#include <vide/type/enum.hpp>

#include <cstddef>
#include <cstdint>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"


namespace { // ------------------------------------------------------------------------------------------

enum class Sparse : int32_t {
	read = 1,
	write = 4,
};

enum class Handle : uint32_t {};

enum class [[=vide::enumerators]] Mode : int32_t {
	read = 1,
	write = 4,
};

enum class [[=vide::unbounded]] Flags : uint8_t {
	read = 1,
	write = 2,
};

// No default domain: serializing Sparse or Handle fails to compile (compile_fail/strict_enum_domain.cpp)
static_assert(!vide::enum_domain::is_unbounded<Sparse>);
static_assert(!vide::enum_domain::is_unbounded<Handle>);
static_assert(!vide::enum_domain::is_unbounded<Mode>);
static_assert(vide::enum_domain::is_unbounded<Flags>);
static_assert(vide::enum_domain::is_unbounded<std::byte>);

} // namespace ------------------------------------------------------------------------------------------

TEST_CASE_TEMPLATE("strict enum serialization", Ar, VIDE_ALL_ARCHIVES) {
	check_roundtrip<Ar>(Mode::write);
	check_roundtrip<Ar>(Flags{3});
	check_roundtrip<Ar>(std::byte{42});
	CHECK_FALSE(saves<Ar>(Mode{2}));
}
