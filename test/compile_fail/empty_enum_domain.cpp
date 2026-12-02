// Expected: no enumerators in the enum \[Handle\], its enumerators domain is empty
// Expected: Specify one domain

#include <vide/archive/binary.hpp>
#include <vide/type/enum.hpp>


enum class [[=vide::enumerators]] Handle : int {};

void save_it(vide::BinaryOutputArchive& ar, const Handle& value) {
	ar(value);
}
