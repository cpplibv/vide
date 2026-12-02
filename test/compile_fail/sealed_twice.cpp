// Expected: cannot serialize \[std::unique_ptr<Circle>\]: the hierarchy of \[Circle\]
// Expected: is sealed more than once, by \[Circle\], \[Shape\]\. A hierarchy has one \[\[=vide::sealed\{\.\.\.\}\]\], on one class

#include <vide/archive/binary.hpp>
#include <vide/type/sealed.hpp>

#include <memory>
#include <sstream>


struct Circle;

struct [[=vide::sealed{^^Circle}]] Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

struct [[=vide::sealed{^^Circle}]] Circle : Shape {
	template <class Archive> void serialize(Archive&) {}
};

void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	std::unique_ptr<Circle> p;
	ar(p);
}
