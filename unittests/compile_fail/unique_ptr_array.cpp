// Expected: cannot serialize \[std::unique_ptr<int \[\].*\]: the pointer does not know the length of its array
// Expected: Use std::vector or a std::unique_ptr to std::array instead

#include <vide/archives/binary.hpp>
#include <vide/types/memory.hpp>

#include <memory>
#include <sstream>


void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	const auto p = std::make_unique<int[]>(3);
	ar(p);
}
