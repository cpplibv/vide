// Expected: cannot serialize \[std::shared_ptr<Circle>\]: \[Circle\] is in a sealed hierarchy,
// Expected: its pointers serialize through vide/type/sealed\.hpp\. Include it where the pointer is serialized

#include <vide/archive/binary.hpp>
#include <vide/sealed.hpp>
#include <vide/type/memory.hpp>
#include <vide/type/polymorphic.hpp>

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

// vide/type/sealed.hpp is left out on purpose; vide/type/polymorphic.hpp does not take sealed hierarchies
void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	std::shared_ptr<Circle> p;
	ar(p);
}
