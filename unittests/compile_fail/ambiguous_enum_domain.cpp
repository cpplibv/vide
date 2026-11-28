//
// Expected: more than one domain for the enum \[Color\]: \[\[=vide::enumerators\]\], count \[\[=vide::end_value\]\]\.
// Expected: Specify one domain

#include <vide/archives/binary.hpp>
#include <vide/types/enum.hpp>


enum class [[=vide::enumerators]] Color {
	red,
	green,
	count [[=vide::end_value]],
};

void save_it(vide::BinaryOutputArchive& ar, const Color& value) {
	ar(value);
}
