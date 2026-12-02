#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/type/memory.hpp>
#include <vide/type/polymorphic.hpp>
#include <vide/type/sealed.hpp>
#include <vide/type/std_tuple.hpp>
#include <vide/type/std_vector.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <tuple>
#include <typeinfo>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/my_intrusive_ptr_polymorphic.hpp"
#include "common/my_shared_ptr.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


// Sealed hierarchies: a closed set of types behind a polymorphic pointer, stored by position, no registration.
// v1 is the program as it was, v2 the one that loads its data: Teleport, Shout and Dash were removed (^^void), Sprint,
// Heal, Hover and Chain were added


namespace v1 {

struct Move;
struct Attack;
struct Teleport;
struct Shout;
struct Dash;

struct [[=vide::sealed{^^Move, ^^Attack, ^^Teleport, ^^Shout, ^^Dash}]] Command {
	int tick = 0;

	virtual ~Command() = default;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("tick", tick);
	}
};

struct Move : Command {
	int x = 0;
	int y = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
		ar.nvp("x", x);
		ar.nvp("y", y);
	}
};

struct Attack : Command {
	int target = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
		ar.nvp("target", target);
	}
};

struct Teleport : Command {
	int x = 0;
	int y = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
		ar.nvp("x", x);
		ar.nvp("y", y);
	}
};

struct Shout : Command {
	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
	}
};

struct Dash : Command {
	int speed = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
		ar.nvp("speed", speed);
	}
};

} // namespace v1

// -------------------------------------------------------------------------------------------------

namespace v2 {

struct Move;
struct Attack;
struct Sprint;
struct Heal;
struct Hover;
struct Chain;

constexpr auto CommandSeal = vide::sealed{
		^^Move,
		^^Attack,
		^^void,
		^^void,
		^^void,
		^^Sprint,
		^^Heal,
		^^Hover,
		^^Chain,
};
struct [[=CommandSeal]] Command {
	int tick = 0;

	virtual ~Command() = default;

	virtual bool equals(const Command& other) const {
		return typeid(*this) == typeid(other) && tick == other.tick;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("tick", tick);
	}
};

struct Move : Command {
	int x = 0;
	int y = 0;

	Move() = default;
	Move(int tick, int x, int y) :
		x(x),
		y(y) {
		this->tick = tick;
	}

	bool equals(const Command& other) const override {
		const auto* move = dynamic_cast<const Move*>(&other);
		return Command::equals(other) && x == move->x && y == move->y;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Command>(this);
		ar.nvp("x", x);
		ar.nvp("y", y);
	}
};

/// Below another type of the set
struct Sprint : Move {
	int speed = 0;

	Sprint() = default;
	Sprint(int tick, int x, int y, int speed) :
		Move(tick, x, y),
		speed(speed) {}

	bool equals(const Command& other) const override {
		return Move::equals(other) && speed == dynamic_cast<const Sprint&>(other).speed;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Move>(this);
		ar.nvp("speed", speed);
	}
};

/// Private members and serialization function, through vide::access
class Attack : public Command {
	friend class vide::access;

	int target = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Command>(this);
		ar.nvp("target", target);
	}

public:
	Attack() = default;
	Attack(int tick, int target) :
		target(target) {
		this->tick = tick;
	}

	bool equals(const Command& other) const override {
		return Command::equals(other) && target == dynamic_cast<const Attack&>(other).target;
	}
};

struct Heal : Command {
	std::vector<int> targets;

	bool equals(const Command& other) const override {
		return Command::equals(other) && targets == dynamic_cast<const Heal&>(other).targets;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Command>(this);
		ar.nvp("targets", targets);
	}
};

/// Through a virtual base: saving reaches it with a dynamic_cast
struct Hover : virtual Command {
	int height = 0;

	bool equals(const Command& other) const override {
		return Command::equals(other) && height == dynamic_cast<const Hover&>(other).height;
	}

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template virtual_base_class<Command>(this);
		ar.nvp("height", height);
	}
};

/// Refers back to a command loading at the same time, itself in a cycle
struct Chain : Command {
	std::weak_ptr<Command> back;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Command>(this);
		ar.nvp("back", back);
	}
};

/// Not in the set
struct Shout : Command {
	template <class Archive>
	void serialize(Archive& ar) {
		ar.template base_class<Command>(this);
	}
};

using Script = std::vector<std::unique_ptr<Command>>;

bool equal(const Command* a, const Command* b) {
	if (a == nullptr || b == nullptr)
		return a == b;
	return a->equals(*b);
}

void check_equal(const Script& loaded, const Script& expected) {
	REQUIRE_EQ(loaded.size(), expected.size());
	for (std::size_t i = 0; i < loaded.size(); ++i) {
		INFO("command ", i);
		CHECK(equal(loaded[i].get(), expected[i].get()));
	}
}

Script make_script() {
	Script script;
	script.push_back(std::make_unique<Move>(1, 10, 20));
	script.push_back(nullptr);
	script.push_back(std::make_unique<Attack>(2, 7));
	script.push_back(std::make_unique<Sprint>(3, -5, 6, 9));
	auto heal = std::make_unique<Heal>();
	heal->tick = 4;
	heal->targets = {1, 2, 3};
	script.push_back(std::move(heal));
	script.push_back(std::make_unique<Move>(5, 0, 1));
	auto hover = std::make_unique<Hover>();
	hover->tick = 6;
	hover->height = 7;
	script.push_back(std::move(hover));
	return script;
}

} // namespace v2

// -------------------------------------------------------------------------------------------------

/// Sealed, counted by my::intrusive_ptr: a shared pointer that adopts its objects
namespace counted {

struct Leaf;

struct [[=vide::sealed{^^Leaf}]] Node {
	mutable int ref_count = 0;
	int value = 0;

	virtual ~Node() = default;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}
};

struct Leaf : Node {
	int extra = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Node>(this);
		ar.nvp("extra", extra);
	}
};

} // namespace counted

/// Sealed below a base whose pointers go through the registry
namespace mixed {

struct Base {
	int base = 0;

	virtual ~Base() = default;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("base", base);
	}
};

struct Leaf;

struct [[=vide::sealed{^^Leaf}]] Node : Base {
	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Base>(this);
	}
};

struct Leaf : Node {
	int value = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<Node>(this);
		ar.nvp("value", value);
	}
};

} // namespace mixed

VIDE_REGISTER_TYPE(mixed::Leaf)

// -------------------------------------------------------------------------------------------------

/// Archives of every format, plain and proxied: none of them is registered anywhere
TEST_CASE_TEMPLATE("sealed hierarchy", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("every type, and null") {
		const v2::Script script = v2::make_script();
		const CallLog calls;
		const auto loaded = roundtrip<Ar>(script);
		v2::check_equal(loaded, script);

		calls.check<v2::Move>(3); // Sprint is a Move too
		calls.check<v2::Sprint>(1);
		calls.check<v2::Attack>(1);
		calls.check<v2::Heal>(1);
		calls.check<v2::Hover>(1);
		calls.check<v2::Command>(6);
		calls.check_once_per_object();
	}

	SUBCASE("pointer to a class below the sealed one") {
		std::vector<std::unique_ptr<v2::Move>> moves;
		moves.push_back(std::make_unique<v2::Move>(1, 2, 3));
		moves.push_back(std::make_unique<v2::Sprint>(4, 5, 6, 7));
		moves.push_back(nullptr);

		const auto loaded = roundtrip<Ar>(moves);
		REQUIRE_EQ(loaded.size(), moves.size());
		for (std::size_t i = 0; i < loaded.size(); ++i)
			CHECK(v2::equal(loaded[i].get(), moves[i].get()));
	}

	SUBCASE("same data through any pointer of the hierarchy") {
		const auto saved = save<Ar>(std::unique_ptr<v2::Move>(std::make_unique<v2::Sprint>(1, 2, 3, 4)));
		const auto loaded = load<Ar, std::unique_ptr<v2::Command>>(saved);
		const v2::Sprint expected(1, 2, 3, 4);
		CHECK(v2::equal(loaded.get(), &expected));
	}

	SUBCASE("pointer to const") {
		const std::unique_ptr<const v2::Command> attack = std::make_unique<const v2::Attack>(1, 2);
		const auto loaded = roundtrip<Ar>(attack);
		CHECK(v2::equal(loaded.get(), attack.get()));
	}

	SUBCASE("loading replaces the object held before") {
		std::unique_ptr<v2::Command> target = std::make_unique<v2::Heal>();
		load_into<Ar>(save<Ar>(std::unique_ptr<v2::Command>(std::make_unique<v2::Attack>(1, 2))), target);
		CHECK(typeid(*target) == typeid(v2::Attack));

		load_into<Ar>(save<Ar>(std::unique_ptr<v2::Command>()), target);
		CHECK_EQ(target, nullptr);
	}
}

TEST_CASE_TEMPLATE("sealed hierarchy migration", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("a kept position loads the data of the older program") {
		std::vector<std::unique_ptr<v1::Command>> old;
		auto move = std::make_unique<v1::Move>();
		move->tick = 1;
		move->x = 2;
		move->y = 3;
		old.push_back(std::move(move));
		old.push_back(nullptr);
		auto attack = std::make_unique<v1::Attack>();
		attack->tick = 4;
		attack->target = 5;
		old.push_back(std::move(attack));

		const auto loaded = load<Ar, v2::Script>(save<Ar>(old));

		v2::Script expected;
		expected.push_back(std::make_unique<v2::Move>(1, 2, 3));
		expected.push_back(nullptr);
		expected.push_back(std::make_unique<v2::Attack>(4, 5));
		v2::check_equal(loaded, expected);
	}

	SUBCASE("a removed position throws") {
		std::vector<std::unique_ptr<v1::Command>> teleport;
		teleport.push_back(std::make_unique<v1::Teleport>());
		CHECK_THROWS_WITH_AS(((void) load<Ar, v2::Script>(save<Ar>(teleport))),
				doctest::Contains("Cannot load sealed type id 3 into a pointer to 'v2::Command': the position is reserved"), vide::Exception);
	}

	SUBCASE("a position beyond the set throws") {
		std::vector<std::unique_ptr<v2::Command>> newer;
		newer.push_back(std::make_unique<v2::Heal>());
		CHECK_THROWS_WITH_AS(((void) load<Ar, std::vector<std::unique_ptr<v1::Command>>>(save<Ar>(newer))),
				doctest::Contains("Cannot load sealed type id 7 into a pointer to 'v1::Command': no such position"), vide::Exception);
	}
}

TEST_CASE_TEMPLATE("sealed hierarchy errors", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("saving a type outside the set") {
		const std::unique_ptr<v2::Command> shout = std::make_unique<v2::Shout>();
		CHECK_THROWS_WITH_AS(((void) save<Ar>(shout)),
				doctest::Contains("Cannot save a 'v2::Shout' through a pointer to 'v2::Command': it is not in the sealed set"),
				vide::Exception);
	}

	SUBCASE("loading a type the pointer cannot hold") {
		const auto saved = save<Ar>(std::unique_ptr<v2::Command>(std::make_unique<v2::Attack>(1, 2)));
		CHECK_THROWS_WITH_AS(((void) load<Ar, std::unique_ptr<v2::Move>>(saved)),
				doctest::Contains("Cannot load sealed type id 2 into a pointer to 'v2::Move': it is 'v2::Attack'"), vide::Exception);
	}
}

TEST_CASE_TEMPLATE("sealed hierarchy format", Ar, VIDE_BINARY_ARCHIVES) {
	SUBCASE("null is position 0, no valid flag") {
		CHECK_EQ(save<Ar>(std::unique_ptr<v2::Command>()), save<Ar>(vide::sealed_id_t{0}));
	}

	SUBCASE("the position, then the data") {
		const auto saved = save<Ar>(std::unique_ptr<v2::Command>(std::make_unique<v2::Attack>(1, 2)));
		CHECK_EQ(saved, save<Ar>(std::tuple<vide::sealed_id_t, std::int32_t, std::int32_t>{2, 1, 2}));
	}

	SUBCASE("data ending inside the object throws, the object is released") {
		auto saved = save<Ar>(std::unique_ptr<v2::Command>(std::make_unique<v2::Attack>(1, 2)));
		saved.pop_back();
		CHECK_THROWS_AS(((void) load<Ar, std::unique_ptr<v2::Command>>(saved)), vide::Exception);
	}
}

TEST_CASE_TEMPLATE("sealed shared pointers", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("an object is stored once, every pointer to it loads the same one") {
		const auto sprint = std::make_shared<v2::Sprint>(1, 2, 3, 4);
		const auto hover = std::make_shared<v2::Hover>();
		hover->tick = 5;
		hover->height = 6;
		const std::vector<std::shared_ptr<v2::Command>> commands{sprint, nullptr, std::make_shared<v2::Attack>(7, 8), sprint, hover};

		const CallLog calls;
		const auto [loaded, move, hovering] = roundtrip<Ar>(commands, std::shared_ptr<v2::Move>(sprint), std::shared_ptr<v2::Hover>(hover));
		REQUIRE_EQ(loaded.size(), commands.size());
		for (std::size_t i = 0; i < loaded.size(); ++i)
			CHECK(v2::equal(loaded[i].get(), commands[i].get()));
		CHECK(loaded[3] == loaded[0]);
		CHECK(move == loaded[0]);
		CHECK(hovering == loaded[4]); // Through the virtual base

		calls.check<v2::Sprint>(1);
		calls.check<v2::Move>(1);
		calls.check<v2::Attack>(1);
		calls.check<v2::Hover>(1);
		calls.check<v2::Command>(3);
		calls.check_once_per_object();
	}

	SUBCASE("pointer to const") {
		const std::shared_ptr<const v2::Command> attack = std::make_shared<const v2::Attack>(1, 2);
		const auto [first, second] = roundtrip<Ar>(attack, attack);
		CHECK(v2::equal(first.get(), attack.get()));
		CHECK(second == first);
	}

	SUBCASE("a cycle through a weak pointer") {
		const auto chain = std::make_shared<v2::Chain>();
		chain->tick = 1;
		chain->back = chain;

		const auto loaded = roundtrip<Ar>(std::shared_ptr<v2::Command>(chain));
		const auto* loaded_chain = dynamic_cast<const v2::Chain*>(loaded.get());
		REQUIRE_NE(loaded_chain, nullptr);
		CHECK_EQ(loaded_chain->tick, 1);
		CHECK(loaded_chain->back.lock() == loaded);
	}

	SUBCASE("a custom shared pointer adopting its objects") {
		auto* leaf = new counted::Leaf;
		leaf->value = 1;
		leaf->extra = 2;
		const my::intrusive_ptr<counted::Leaf> as_leaf(leaf);
		const my::intrusive_ptr<counted::Node> as_node(as_leaf);

		const CallLog calls;
		const auto [node, loaded_leaf, null] = roundtrip<Ar>(as_node, as_leaf, my::intrusive_ptr<counted::Node>());
		const auto* loaded = dynamic_cast<const counted::Leaf*>(node.get());
		REQUIRE_NE(loaded, nullptr);
		CHECK_EQ(loaded->value, 1);
		CHECK_EQ(loaded->extra, 2);
		CHECK_EQ(loaded_leaf.get(), loaded);
		CHECK_EQ(loaded->ref_count, 2);
		CHECK_FALSE(null);
		calls.check<counted::Leaf>(1);
		calls.check_once_per_object();
	}

	SUBCASE("a custom shared pointer making its objects") {
		const auto sprint = std::make_shared<v2::Sprint>(1, 2, 3, 4);
		const my::shared_ptr<v2::Command> command(sprint);
		const my::shared_ptr<v2::Move> move(sprint);

		const CallLog calls;
		const auto [loaded_command, loaded_move] = roundtrip<Ar>(command, move);
		CHECK(v2::equal(loaded_command.get(), sprint.get()));
		CHECK(loaded_move == loaded_command);
		calls.check<v2::Sprint>(1);
		calls.check_once_per_object();
	}

	SUBCASE("an object shared with registered pointers to a base above the sealed class") {
		const auto leaf = std::make_shared<mixed::Leaf>();
		leaf->base = 1;
		leaf->value = 2;
		const std::shared_ptr<mixed::Base> base = leaf;
		const std::shared_ptr<mixed::Node> node = leaf;

		const auto check = [](const mixed::Base* loaded_base, const mixed::Node* loaded_node, const CallLog& calls) {
			const auto* loaded = dynamic_cast<const mixed::Leaf*>(loaded_node);
			REQUIRE_NE(loaded, nullptr);
			CHECK_EQ(loaded_base, loaded);
			CHECK_EQ(loaded->base, 1);
			CHECK_EQ(loaded->value, 2);
			calls.check<mixed::Leaf>(1);
			calls.check_once_per_object();
		};

		{
			const CallLog calls;
			const auto [registered_first, sealed_second] = roundtrip<Ar>(base, node);
			check(registered_first.get(), sealed_second.get(), calls);
		}
		{
			const CallLog calls;
			const auto [sealed_first, registered_second] = roundtrip<Ar>(node, base);
			check(registered_second.get(), sealed_first.get(), calls);
		}
	}

	SUBCASE("loading a shared object through a pointer it cannot be held by") {
		const std::shared_ptr<v2::Command> attack = std::make_shared<v2::Attack>(1, 2);
		const auto saved = save<Ar>(std::tuple{attack, attack});
		CHECK_THROWS_WITH_AS(((void) load<Ar, std::tuple<std::shared_ptr<v2::Command>, std::shared_ptr<v2::Move>>>(saved)),
				doctest::Contains("Trying to load a polymorphic 'v2::Attack' through a pointer to 'v2::Move', which is not a public base of it"),
				vide::Exception);
	}
}

TEST_CASE_TEMPLATE("sealed shared pointer format", Ar, VIDE_BINARY_ARCHIVES) {
	SUBCASE("the ref, then position and data at its first occurrence; null is ref 0") {
		const std::shared_ptr<v2::Command> attack = std::make_shared<v2::Attack>(1, 2);
		CHECK_EQ(save<Ar>(std::tuple{attack, attack, std::shared_ptr<v2::Command>()}),
				save<Ar>(std::tuple<std::uint32_t, vide::sealed_id_t, std::int32_t, std::int32_t, std::uint32_t, std::uint32_t>{1, 2, 1, 2, 1, 0}));
	}

	SUBCASE("position 0 after a ref throws") {
		const auto saved = save<Ar>(std::tuple<std::uint32_t, vide::sealed_id_t>{1, 0});
		CHECK_THROWS_WITH_AS(((void) load<Ar, std::shared_ptr<v2::Command>>(saved)),
				doctest::Contains("Cannot load sealed type id 0 into a pointer to 'v2::Command': no such position"), vide::Exception);
	}
}

TEST_CASE("sealed hierarchy json") {
	const auto saved = save<JSONArchives>(std::unique_ptr<v2::Command>(std::make_unique<v2::Attack>(1, 2)));
	CHECK_NE(saved.find("\"type\": 2"), std::string::npos);
	CHECK_NE(saved.find("\"target\": 2"), std::string::npos);
}

/// A second type_info of a type, as a shared library may hold: equal to the original, at another address
struct TypeInfoCopy : std::type_info {
	explicit TypeInfoCopy(const std::type_info& type) :
		std::type_info(type.name()) {}
};

TEST_CASE("sealed type of a type_info copy") {
	const TypeInfoCopy attack(typeid(v2::Attack));
	CHECK(vide::sealed_detail::findType(vide::sealed_detail::holdable_types<v2::Command>, attack) == 1);
}
