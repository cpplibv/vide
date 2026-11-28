//

#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <random>
#include <string>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"
#include "common/shared_ptr_helpers.hpp"
#include "test_classes.hpp"


namespace bases_test { // -------------------------------------------------------------------------

// Nothing calls base_class<Shape> or virtual_base_class<Shape>: the casts come from the hierarchy alone
struct Shape {
	virtual ~Shape() = default;
	[[nodiscard]] virtual int area() const = 0;
};

struct Rectangle : Shape {
	int width = 0;
	int height = 0;
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("width", width);
		ar.nvp("height", height);
	}
	[[nodiscard]] int area() const override { return width * height; }
};

struct Square final : Rectangle {
	int tag = 0;
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Rectangle>(this);
		ar.nvp("tag", tag);
	}
};

struct Circle final : virtual Shape {
	int radius = 0;
	template <typename Archive> void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("radius", radius);
	}
	[[nodiscard]] int area() const override { return 3 * radius * radius; }
};

} // namespace bases_test -------------------------------------------------------------------------

VIDE_REGISTER_TYPE(bases_test::Rectangle)
VIDE_REGISTER_TYPE(bases_test::Square)
VIDE_REGISTER_TYPE(bases_test::Circle)

TEST_CASE_TEMPLATE("polymorphic bases never serialized through base_class", Ar, VIDE_ALL_ARCHIVES) {
	using namespace bases_test;

	auto square = std::make_shared<Square>();
	square->width = 3;
	square->height = 4;
	square->tag = 5;

	SUBCASE("non-virtual base") {
		CallLog calls;
		const auto loaded = dcast<Square>(roundtrip<Ar>(std::shared_ptr<Shape>(square)));
		REQUIRE(loaded);
		CHECK_EQ(loaded->area(), 12);
		CHECK_EQ(loaded->tag, 5);
		calls.check<Square>(1);
		calls.check<Rectangle>(1);
	}

	SUBCASE("virtual base") {
		auto circle = std::make_unique<Circle>();
		circle->radius = 2;
		const auto loaded = roundtrip<Ar>(std::unique_ptr<Shape>(std::move(circle)));
		REQUIRE(dynamic_cast<const Circle*>(loaded.get()));
		CHECK_EQ(loaded->area(), 12);
	}

	SUBCASE("object loaded as its own type, referenced again through a base") {
		const std::shared_ptr<Rectangle> rectangle = square;
		const auto [asSquare, asRectangle, asShape] = roundtrip<Ar>(square, rectangle, std::shared_ptr<Shape>(square));
		REQUIRE(asSquare);
		CHECK_EQ(asRectangle.get(), asSquare.get());
		CHECK_EQ(asShape.get(), asSquare.get());
	}
}

TEST_CASE_TEMPLATE("polymorphic pointer to an ambiguous base", Ar, VIDE_ALL_ARCHIVES) {
	std::mt19937 rng = test_rng();
	Initializer init{rng};

	SUBCASE("saving") {
		// Either RootSimpleA subobject is rejected, not only the one a load would bind to
		CHECK_THROWS_WITH_AS((std::ignore = save<Ar>(scast<RootSimpleA>(shared_as<DuplicateNonVirtualBase, LeafNonFinalA_SimpleA>(init)))),
				doctest::Contains("save a polymorphic 'DuplicateNonVirtualBase' through a pointer to 'RootSimpleA', an ambiguous base: it holds 2 'RootSimpleA' subobjects"),
				vide::Exception);
		CHECK_THROWS_AS((std::ignore = save<Ar>(scast<RootSimpleA>(shared_as<DuplicateNonVirtualBase, LeafNonFinalB_SimpleA>(init)))),
				vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = save<Ar>(std::unique_ptr<RootSimpleA>(static_cast<LeafNonFinalB_SimpleA*>(new StressAggregate(init))))),
				doctest::Contains("it holds 3 'RootSimpleA' subobjects"),
				vide::Exception);
	}

	SUBCASE("loading") {
		const std::string data = save<Ar>(shared_as<DuplicateNonVirtualBase, LeafNonFinalA_SimpleA>(init));
		CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::shared_ptr<RootSimpleA>>(data)),
				doctest::Contains("load a polymorphic 'DuplicateNonVirtualBase' through a pointer to 'RootSimpleA', an ambiguous base"),
				vide::Exception);
	}
}
