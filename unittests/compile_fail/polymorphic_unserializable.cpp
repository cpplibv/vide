//
// Expected: cannot register the polymorphic type \[Shape\]: none of the registered archives can serialize it
// Expected: Registered archives: vide::BinaryOutputArchive, vide::BinaryInputArchive

#include <vide/archives/binary.hpp>
#include <vide/types/polymorphic.hpp>


struct Shape {
	virtual ~Shape() = default;
};

VIDE_REGISTER_TYPE(Shape)
