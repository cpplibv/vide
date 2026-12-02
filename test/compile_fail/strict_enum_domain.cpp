// Expected: no domain for the enum \[Mode\], VIDE_STRICT_ENUM_DOMAIN requires one
// Expected: Specify one domain

#define VIDE_STRICT_ENUM_DOMAIN 1

#include <vide/archive/binary.hpp>
#include <vide/type/enum.hpp>


enum class Mode {
	read,
	write,
};

void save_it(vide::BinaryOutputArchive& ar, const Mode& value) {
	ar(value);
}
