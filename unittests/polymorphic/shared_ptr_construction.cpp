//

#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>
#include <vide/types/std_tuple.hpp>

#include <memory>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


struct SharedBase {
	int value = 0;

	virtual ~SharedBase() = default;

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("value", value);
	}
};

/// enable_shared_from_this below the pointee type: only an owner created as a SharedFromThis connects it
struct SharedFromThis : SharedBase, std::enable_shared_from_this<SharedFromThis> {
	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<SharedBase>(this);
	}
};

/// Default constructor only reachable through vide::access
class PrivatelyConstructedDerived : public SharedBase {
	friend class vide::access;

	PrivatelyConstructedDerived() = default;

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<SharedBase>(this);
	}

public:
	explicit PrivatelyConstructedDerived(int value) {
		this->value = value;
	}
};

VIDE_REGISTER_TYPE(SharedFromThis)
VIDE_REGISTER_TYPE(PrivatelyConstructedDerived)

TEST_CASE_TEMPLATE("polymorphic std::shared_ptr construction", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("enable_shared_from_this of the dynamic type") {
		const auto object = std::make_shared<SharedFromThis>();
		object->value = 1;
		const auto [through_base, exact] = roundtrip<Ar>(std::tuple{std::shared_ptr<SharedBase>{object}, object});

		const auto* loaded = dynamic_cast<const SharedFromThis*>(through_base.get());
		REQUIRE(loaded);
		CHECK_EQ(loaded->value, 1);
		CHECK_EQ(loaded->weak_from_this().lock(), exact);
		CHECK_EQ(exact.use_count(), through_base.use_count());
	}

	SUBCASE("enable_shared_from_this of the static type") {
		const auto object = std::make_shared<SharedFromThis>();
		const auto loaded = roundtrip<Ar>(object);
		REQUIRE(loaded);
		CHECK_EQ(loaded->weak_from_this().lock(), loaded);
	}

	SUBCASE("private default constructor") {
		const CallLog calls;
		const auto loaded = roundtrip<Ar>(std::shared_ptr<const SharedBase>{std::make_shared<PrivatelyConstructedDerived>(2)});
		REQUIRE(dynamic_cast<const PrivatelyConstructedDerived*>(loaded.get()));
		CHECK_EQ(loaded->value, 2);
		calls.check<PrivatelyConstructedDerived>(1);
		calls.check<SharedBase>(1);
	}
}
