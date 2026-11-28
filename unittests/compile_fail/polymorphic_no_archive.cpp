//
// Expected: cannot register the polymorphic type \[Shape\]: no archive is registered yet
// Expected: Include the archive headers before VIDE_REGISTER_TYPE

#include <vide/types/polymorphic.hpp>


struct Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

VIDE_REGISTER_TYPE(Shape)

#include <vide/archives/binary.hpp>
