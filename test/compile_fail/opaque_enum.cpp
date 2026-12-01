// Expected: cannot serialize the enum \[Opaque\] from an opaque declaration

#include <vide/archive/binary.hpp>
#include <vide/type/enum.hpp>


enum class Opaque : int;

void save_it(vide::BinaryOutputArchive& ar, const Opaque& value) {
	ar(value);
}
