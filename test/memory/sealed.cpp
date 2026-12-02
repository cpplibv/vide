#include <vide/sealed.hpp>
#include <vide/type/memory.hpp>
#include <vide/type/sealed.hpp>
#include <vide/type/std_tuple.hpp>
#include <vide/type/std_vector.hpp>

#include <memory>
#include <typeinfo>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


// Sealed pointers in a test without the registrations of the polymorphic tests: nothing here is registered.
// polymorphic/sealed.cpp covers the rest

namespace sealed_test { // -------------------------------------------------------------------------

struct Command;
struct Move;
struct Dash;

/// Lists itself: a pointer holds a plain Command too
struct [[=vide::sealed{^^Command, ^^Move, ^^Dash}]] Command {
	int priority = 0;

	Command() = default;
	explicit Command(int priority) :
		priority(priority) {}
	virtual ~Command() = default;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("priority", priority);
	}

	/// Same dynamic type, same data
	[[nodiscard]] virtual bool equals(const Command& other) const {
		return typeid(*this) == typeid(other) && priority == other.priority;
	}
};

struct Move : Command {
	int dx = 0;

	Move() = default;
	Move(int priority, int dx) :
		Command(priority),
		dx(dx) {}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Command>(this);
		ar.nvp("dx", dx);
	}

	[[nodiscard]] bool equals(const Command& other) const override {
		return Command::equals(other) && dx == static_cast<const Move&>(other).dx;
	}
};

struct Dash : Move {
	int boost = 0;

	Dash() = default;
	Dash(int priority, int dx, int boost) :
		Move(priority, dx),
		boost(boost) {}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Move>(this);
		ar.nvp("boost", boost);
	}

	[[nodiscard]] bool equals(const Command& other) const override {
		return Move::equals(other) && boost == static_cast<const Dash&>(other).boost;
	}
};

struct Square;

/// Abstract root, reached through a virtual base
struct [[=vide::sealed{^^Square}]] Shape {
	virtual ~Shape() = default;

	[[nodiscard]] virtual int area() const = 0;

	template <class Archive>
	void serialize(Archive&) {
		record_call<Archive>(this);
	}
};

struct Square : virtual Shape {
	int side = 0;

	Square() = default;
	explicit Square(int side) :
		side(side) {}

	[[nodiscard]] int area() const override {
		return side * side;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template virtual_base_class<Shape>(this);
		ar.nvp("side", side);
	}
};

} // namespace sealed_test -------------------------------------------------------------------------

using namespace sealed_test;

TEST_CASE_TEMPLATE("sealed pointers without registration", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();
	const auto random_int = [&] { return random_value<int>(gen); };

	SUBCASE("std::unique_ptr") {
		std::vector<std::unique_ptr<Command>> saved;
		saved.push_back(std::make_unique<Command>(random_int()));
		saved.push_back(std::make_unique<Move>(random_int(), random_int()));
		saved.push_back(std::make_unique<Dash>(random_int(), random_int(), random_int()));

		const CallLog calls;
		const auto loaded = roundtrip<Ar>(saved);

		REQUIRE_EQ(loaded.size(), saved.size());
		for (std::size_t i = 0; i < saved.size(); ++i) {
			REQUIRE(loaded[i]);
			CHECK(loaded[i]->equals(*saved[i]));
		}
		calls.check<Command>(3);
		calls.check<Move>(2);
		calls.check<Dash>(1);
	}

	SUBCASE("std::shared_ptr, referenced again through a pointer below the root") {
		const std::shared_ptr<Command> dash = std::make_shared<Dash>(random_int(), random_int(), random_int());

		const CallLog calls;
		const auto [first, second] = roundtrip<Ar>(dash, std::static_pointer_cast<Move>(dash));

		REQUIRE(first);
		CHECK(first->equals(*dash));
		CHECK_EQ(static_cast<Command*>(second.get()), first.get());
		calls.check<Dash>(1);
	}
}

TEST_CASE_TEMPLATE("sealed hierarchy with an abstract root and a virtual base", Ar, VIDE_ALL_ARCHIVES) {
	const std::shared_ptr<Shape> shared = std::make_shared<Square>(3);
	const std::unique_ptr<Shape> unique = std::make_unique<Square>(4);

	const CallLog calls;
	const auto [shared1, shared2, unique1] = roundtrip<Ar>(shared, std::dynamic_pointer_cast<Square>(shared), unique);

	REQUIRE(shared1);
	REQUIRE(unique1);
	CHECK_EQ(shared1->area(), 9);
	CHECK_EQ(unique1->area(), 16);
	CHECK_EQ(static_cast<Shape*>(shared2.get()), shared1.get());
	calls.check<Square>(2);
	calls.check<Shape>(2);
}
