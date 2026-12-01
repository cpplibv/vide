// Expected: cannot name the polymorphic type \[Box<int>\] in archives: template specializations
// Expected: Register it with VIDE_REGISTER_TYPE_WITH_NAME

#include <vide/archive/binary.hpp>
#include <vide/type/polymorphic.hpp>


template <class T>
struct Box {
	T value{};
	virtual ~Box() = default;
	template <class Archive> void serialize(Archive& ar) { ar.nvp("value", value); }
};

VIDE_REGISTER_TYPE(Box<int>)
