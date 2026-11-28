//

#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>
#include <vide/types/std_tuple.hpp>

#include <memory>
#include <random>
#include <string>
#include <string_view>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/my_intrusive_ptr_polymorphic.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "test_classes.hpp"


namespace type_mismatch_test { // ------------------------------------------------------------------

// Never passed to VIDE_REGISTER_TYPE
struct UnregisteredLeaf final : RootSimpleA {
	template <typename Archive> void serialize(Archive& ar) {
		ar.template base_class<RootSimpleA>(this);
	}
};

} // namespace type_mismatch_test ------------------------------------------------------------------

/// Saves pointer twice; loading the second reference through Mismatched (another pointee or pointer type) throws
template <typename Ar, typename Mismatched, typename Pointer>
void check_second_reference_mismatch(const Pointer& pointer) {
	const std::string data = save<Ar>(std::tuple{pointer, pointer});
	CHECK_THROWS_AS((std::ignore = load<Ar, std::tuple<Pointer, Mismatched>>(data)), vide::Exception);
}

TEST_CASE_TEMPLATE("polymorphic pointer type mismatch", Ar, VIDE_ALL_ARCHIVES) {
	std::mt19937 rng = test_rng();
	Initializer init{rng};

	SUBCASE("derived object, unrelated polymorphic pointee") {
		check_second_reference_mismatch<Ar, std::shared_ptr<RootSimpleB>>(
				std::shared_ptr<RootSimpleA>{std::make_shared<LeafNonFinalA_SimpleA>(init)});
	}

	SUBCASE("base object, unrelated polymorphic pointee") {
		check_second_reference_mismatch<Ar, std::shared_ptr<RootSimpleB>>(std::make_shared<RootSimpleA>(init));
	}

	SUBCASE("derived object, non polymorphic pointee") {
		check_second_reference_mismatch<Ar, std::shared_ptr<int>>(
				std::shared_ptr<RootSimpleA>{std::make_shared<LeafNonFinalA_SimpleA>(init)});
	}

	SUBCASE("base object, non polymorphic pointee") {
		check_second_reference_mismatch<Ar, std::shared_ptr<int>>(std::make_shared<RootSimpleA>(init));
	}

	SUBCASE("non polymorphic object, polymorphic pointee") {
		check_second_reference_mismatch<Ar, std::shared_ptr<RootSimpleA>>(std::make_shared<int>(32));

		const auto pointer = std::make_shared<int>(32);
		const std::string data = save<Ar>(std::tuple{pointer, pointer});
		CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::tuple<std::shared_ptr<int>, std::shared_ptr<RootSimpleA>>>(data)),
				doctest::Contains("previously loaded as non-polymorphic type 'int', but now it is requested as polymorphic type 'RootSimpleA'"),
				vide::Exception);
	}

	SUBCASE("unknown type name") {
		std::string data = save<Ar>(std::shared_ptr<RootSimpleA>{std::make_shared<LeafNonFinalA_SimpleA>(init)});
		const auto name = data.find("LeafNonFinalA_SimpleA");
		REQUIRE(name != std::string::npos);
		data[name + std::string_view("LeafNonFinal").size()] = 'X'; // Same length, so binary sizes stay valid
		CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::shared_ptr<RootSimpleA>>(data)),
				doctest::Contains("unregistered polymorphic type: LeafNonFinalX_SimpleA"),
				vide::Exception);
	}

	SUBCASE("unregistered dynamic type") {
		const std::shared_ptr<RootSimpleA> pointer = std::make_shared<type_mismatch_test::UnregisteredLeaf>();
		CHECK_THROWS_WITH_AS((std::ignore = save<Ar>(pointer)),
				doctest::Contains("Trying to save [polymorphic not abstract] an unregistered polymorphic type: type_mismatch_test::UnregisteredLeaf"),
				vide::Exception);
	}

	SUBCASE("same pointee, other smart pointer type") {
		check_second_reference_mismatch<Ar, my::intrusive_ptr<TestRefCountedPolymorphic>>(
				std::make_shared<TestRefCountedPolymorphic>(32));
	}
}
