#include <vide/types/common.hpp>
#include <vide/types/std_string.hpp>

#include <cstdint>
#include <string>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/sample_structs.hpp"


namespace { // -------------------------------------------------------------------------------------

/// C arrays cannot be returned or compared: held by a struct
template <typename Array>
struct ArrayOwner {
	Array values{};

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("values", values);
	}

	bool operator==(const ArrayOwner&) const = default;
};

} // namespace -------------------------------------------------------------------------------------

TEST_CASE_TEMPLATE("C arrays", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("arithmetic") { // One binary_data() block in binary archives
		check_roundtrip<Ar>(ArrayOwner<std::int32_t[4]>{{1, -2, 3, -4}});
		check_roundtrip<Ar>(ArrayOwner<double[2][3]>{{{1.5, 2, 3}, {4, 5, -6.25}}});
		check_roundtrip<Ar>(ArrayOwner<std::uint8_t[2][2][2]>{{{{1, 2}, {3, 4}}, {{5, 6}, {7, 255}}}});
	}

	SUBCASE("bool") { // Not binary serializable: element by element
		check_roundtrip<Ar>(ArrayOwner<bool[2][2]>{{{true, false}, {false, true}}});
	}

	SUBCASE("structs") {
		check_roundtrip<Ar>(ArrayOwner<StructInternalSerialize[3]>{{{1, 2}, {3, 4}, {5, 6}}});
		check_roundtrip<Ar>(ArrayOwner<StructInternalSerialize[2][2]>{{{{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}}});
		check_roundtrip<Ar>(ArrayOwner<std::string[2][2]>{{{"a", "bb"}, {"", "dddd"}}});
	}
}
