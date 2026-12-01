// Expected: no enumerators in the enum \[Handle\], its enumerators domain is empty
// Expected: VIDE_STRICT_ENUM_DOMAIN gives every enum without a domain its enumerators
// Expected: Specify one domain

#define VIDE_STRICT_ENUM_DOMAIN 1

#include <vide/archive/binary.hpp>
#include <vide/type/enum.hpp>


enum class Handle : int {};

void save_it(vide::BinaryOutputArchive& ar, const Handle& value) {
	ar(value);
}
