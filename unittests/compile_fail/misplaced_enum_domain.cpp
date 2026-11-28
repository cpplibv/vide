//
// Expected: misplaced domain in the enum \[Color\]: \[\[=vide::end_value\]\] on the enum\.
// Expected: Bare vide::end_value and vide::max_value mark the enumerator holding the bound

#include <vide/archives/binary.hpp>
#include <vide/types/enum.hpp>


enum class [[=vide::end_value]] Color {
	red,
	green,
	count,
};

void save_it(vide::BinaryOutputArchive& ar, const Color& value) {
	ar(value);
}
