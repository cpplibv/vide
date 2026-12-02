// Expected: cannot serialize \[std::unique_ptr<Shape>\]: \[Shape\] is polymorphic,
// Expected: its pointers serialize through vide/type/polymorphic\.hpp\. Include it where the pointer is serialized

#include <vide/archive/binary.hpp>
#include <vide/type/memory.hpp>

#include <memory>
#include <sstream>


struct Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

// vide/type/polymorphic.hpp is left out on purpose
void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	std::unique_ptr<Shape> p;
	ar(p);
}
