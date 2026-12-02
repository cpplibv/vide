// Expected: cannot serialize \[std::unique_ptr<Shape>\]: the sealed \[Shape\]
// Expected: lists vide::sealed\{\^\^Circle, \^\^Square, \^\^Circle, \^\^Shape, \^\^Hexagon, \^\^int, \^\^void, \^\^vide\}, which has invalid positions:
// Expected: 1: \[Circle\] is listed more than once
// Expected: 2: \[Square\] is not derived from \[Shape\] through a public, unambiguous base
// Expected: 3: \[Circle\] is listed more than once
// Expected: 4: \[Shape\] is abstract, no object can have it as its type
// Expected: 5: \[Hexagon\] is incomplete: include its definition where the pointer is serialized
// Expected: 6: \[int\] is not derived from \[Shape\]
// Expected: 8: \[vide\] is not a type

#include <vide/archive/binary.hpp>
#include <vide/type/sealed.hpp>

#include <memory>
#include <sstream>


struct Shape;
struct Circle;
struct Square;
struct Hexagon;
using Round = Circle; // Listed as Circle: aliases are resolved

struct [[=vide::sealed{^^Circle, ^^Square, ^^Round, ^^Shape, ^^Hexagon, ^^int, ^^void, ^^vide}]] Shape {
	virtual ~Shape() = default;
	virtual void draw() = 0;
	template <class Archive> void serialize(Archive&) {}
};

struct Circle : Shape {
	void draw() override {}
	template <class Archive> void serialize(Archive&) {}
};

struct Square {
	template <class Archive> void serialize(Archive&) {}
};

void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	std::unique_ptr<Shape> p;
	ar(p);
}
