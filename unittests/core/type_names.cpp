//

#include <vide/details/util.hpp>

#include <typeinfo>
#include <vector>

#include <doctest/doctest.h>


namespace mynamespace {
struct MyCustomClass {};
} // namespace mynamespace

TEST_CASE("type names") {
	CHECK_EQ(vide::util::type_name<mynamespace::MyCustomClass>, "mynamespace::MyCustomClass");
	CHECK_EQ(vide::util::type_name<std::vector<int>>, "std::vector<int>");
#ifdef _MSC_VER
	CHECK_EQ(vide::util::demangle(typeid(mynamespace::MyCustomClass).name()), "struct mynamespace::MyCustomClass");
#else
	CHECK_EQ(vide::util::demangle(typeid(mynamespace::MyCustomClass).name()), "mynamespace::MyCustomClass");
#endif
	CHECK_EQ(vide::util::demangle("not a mangled name"), "not a mangled name");
}
