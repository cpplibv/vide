//

#include <vide/exception.hpp>
#include <vide/types/memory.hpp>
#include <vide/types/polymorphic.hpp>

#include <memory>
#include <string>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/my_intrusive_ptr_polymorphic.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


/// Throws once its own data is loading, after the pointer serializer constructed it
struct FailingLoad : TestRefCountedPolymorphic {
	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.template base_class<TestRefCountedPolymorphic>(this);
		if constexpr (Archive::is_input)
			throw vide::Exception("FailingLoad failed");
	}
};

VIDE_REGISTER_TYPE(FailingLoad)

using Base = TestRefCountedPolymorphic;

/// Loading saved over previous throws; previous still points to its own object
template <typename Ar, typename Pointer>
void check_previous_kept(const Pointer& saved, Pointer previous) {
	const std::string data = save<Ar>(saved);
	const auto* const object = previous.get();
	CHECK_THROWS_WITH_AS(load_into<Ar>(data, previous), doctest::Contains("FailingLoad failed"), vide::Exception);
	CHECK_EQ(previous.get(), object);
}

TEST_CASE_TEMPLATE("polymorphic pointer load that throws", Ar, VIDE_ALL_ARCHIVES) {
	SUBCASE("std::shared_ptr") {
		check_previous_kept<Ar>(std::shared_ptr<Base>{std::make_shared<FailingLoad>()}, std::make_shared<Base>(1));
		check_previous_kept<Ar>(std::make_shared<FailingLoad>(), std::make_shared<FailingLoad>());
	}

	SUBCASE("std::unique_ptr") {
		check_previous_kept<Ar>(std::unique_ptr<Base>{std::make_unique<FailingLoad>()}, std::make_unique<Base>(1));
		check_previous_kept<Ar>(std::make_unique<FailingLoad>(), std::make_unique<FailingLoad>());
	}

	SUBCASE("custom smart pointer") {
		check_previous_kept<Ar>(my::intrusive_ptr<Base>{new FailingLoad}, my::intrusive_ptr<Base>{new Base{1}});
		check_previous_kept<Ar>(my::intrusive_ptr<FailingLoad>{new FailingLoad}, my::intrusive_ptr<FailingLoad>{new FailingLoad});
	}
}
