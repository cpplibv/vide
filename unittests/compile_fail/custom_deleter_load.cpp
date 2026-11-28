//
// Expected: cannot load \[std::unique_ptr<int, FreeDeleter>\]: it creates the object with new, which only
// Expected: std::default_delete releases

#include <vide/archives/binary.hpp>
#include <vide/types/memory.hpp>

#include <cstdlib>
#include <memory>
#include <sstream>


struct FreeDeleter {
	void operator()(int* p) const { std::free(p); }
};

void load_it() {
	std::istringstream is;
	vide::BinaryInputArchive ar(is);
	std::unique_ptr<int, FreeDeleter> p;
	ar(p);
}
