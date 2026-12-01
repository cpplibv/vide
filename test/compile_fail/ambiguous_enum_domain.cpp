// Expected: more than one domain for the enum \[Color\]: \[\[=vide::enumerators\]\], count \[\[=vide::end_value\]\]\.
// Expected: Specify one domain

#include <vide/archive/binary.hpp>
#include <vide/type/enum.hpp>


enum class [[=vide::enumerators]] Color {
	red,
	green,
	count [[=vide::end_value]],
};

void save_it(vide::BinaryOutputArchive& ar, const Color& value) {
	ar(value);
}
