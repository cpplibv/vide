//
// Expected: cannot load polymorphic objects into \[my::shared<Shape>\]: the registry makes only
// Expected: std::shared_ptr owners

#include <vide/archives/binary.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <sstream>


struct Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

namespace my {
template <class T>
struct shared : std::shared_ptr<T> {};
} // namespace my

template <class T>
struct vide::smart_ptr_traits<my::shared<T>> {
	using element_type = T;
	static constexpr bool shared = true;
	static constexpr const SmartPtrTag& tag = vide::type_tag_std_shared_ptr;
	using stored_type = my::shared<void>;
	static my::shared<T> make();
	static my::shared<T> share(const stored_type&, T*);
};

void load_it() {
	std::istringstream is;
	vide::BinaryInputArchive ar(is);
	my::shared<Shape> p;
	ar(p);
}
