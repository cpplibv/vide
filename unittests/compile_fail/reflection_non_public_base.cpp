//
// Expected: cannot reflect the non-public base \[Hidden\] of \[Holder\]
// Expected: Make the base public

#include <vide/archives/binary.hpp>
#include <vide/types/reflection.hpp>


struct Hidden {
	int a = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar(a);
	}
};

struct [[=vide::reflect]] Holder : private Hidden {
	int b = 0;
};

void save_it(vide::BinaryOutputArchive& ar, const Holder& value) {
	ar(value);
}
