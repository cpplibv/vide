// Expected: cannot serialize \[std::unique_ptr<Square>\]: \[Square\] derives from the sealed \[Shape\],
// Expected: but neither it nor a class below it is in vide::sealed\{\^\^Circle\}
// Expected: Add \^\^Square to the end of the set to serialize it

#include <vide/archive/binary.hpp>
#include <vide/type/sealed.hpp>

#include <memory>
#include <sstream>


struct Circle;

struct [[=vide::sealed{^^Circle}]] Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

struct Circle : Shape {
	template <class Archive> void serialize(Archive&) {}
};

/// Derived from the sealed Shape, but not in its set
struct Square : Shape {
	template <class Archive> void serialize(Archive&) {}
};

void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	std::unique_ptr<Square> p;
	ar(p);
}
