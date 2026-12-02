// Expected: cannot serialize \[my::handle<int>\]: its vide::smart_ptr_traits must describe one way of owning an object
// Expected: shared and adopt\(\), or stored_type, make\(\) and share\(\)

#include <vide/archive/binary.hpp>
#include <vide/type/memory.hpp>

#include <memory>
#include <sstream>


namespace my {
template <class T>
struct handle : std::unique_ptr<T> {};
} // namespace my

// adopt() without shared
template <class T>
struct vide::smart_ptr_traits<my::handle<T>> {
	using element_type = T;
	static my::handle<T> adopt(T*);
};

void save_it() {
	std::ostringstream os;
	vide::BinaryOutputArchive ar(os);
	const my::handle<int> p;
	ar(p);
}
