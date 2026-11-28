//

#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <random>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "test_classes.hpp"


// Loaded into non null pointers: a skipped load would leave them set
TEST_CASE_TEMPLATE("null polymorphic pointers", Ar, VIDE_ALL_ARCHIVES) {
	std::mt19937 rng = test_rng();
	Initializer init{rng};

	SUBCASE("std::unique_ptr") {
		std::unique_ptr<RootSimpleA> pointer = std::make_unique<LeafNonFinalA_SimpleA>(init);
		load_into<Ar>(save<Ar>(std::unique_ptr<RootSimpleA>{}), pointer);
		CHECK_FALSE(pointer);
	}

	SUBCASE("std::shared_ptr") {
		std::shared_ptr<RootSimpleA> pointer = std::make_shared<LeafNonFinalA_SimpleA>(init);
		load_into<Ar>(save<Ar>(std::shared_ptr<RootSimpleA>{}), pointer);
		CHECK_FALSE(pointer);
	}
}
