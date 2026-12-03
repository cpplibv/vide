#include <cstdint>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <utility>

#include <doctest/doctest.h>

#include <vide/macros.hpp>

#include "common/archives.hpp"
#include "common/serialization_calls.hpp"


/// Records the archive version its serializer saw, one level below Holder
struct VersionReader {
	static constexpr std::uint32_t none = std::numeric_limits<std::uint32_t>::max();

	int x = 0;
	mutable std::uint32_t saved_with = none;
	std::uint32_t loaded_with = none;

	template <class Archive>
	void save(Archive& ar) const {
		record_call<Archive>(this);
		ar.nvp("x", x);
		saved_with = ar.archive_version();
	}

	template <class Archive>
	void load(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("x", x);
		loaded_with = ar.archive_version();
	}
};

struct Holder {
	VersionReader reader;

	template <class Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar.nvp("reader", reader);
	}
};

/// Saves holder, with the archive version first when given; returns the archive content
template <typename Ar>
[[nodiscard]] std::string save_holder(const Holder& holder, std::optional<std::uint32_t> version) {
	std::ostringstream os;
	{
		typename Ar::output ar(os);
		CHECK_EQ(ar.archive_version(), 0u);
		if (version)
			CHECK_EQ(ar.archive_version(*version), *version);
		CHECK_EQ(ar.archive_version(), version.value_or(0));
		ar(holder);
	}
	return std::move(os).str();
}

TEST_CASE_TEMPLATE("archive_version", Ar, VIDE_ALL_ARCHIVES) {
	Holder holder;
	holder.reader.x = 42;

	SUBCASE("nested serializers see the declared version") {
		const CallLog calls;
		const std::string data = save_holder<Ar>(holder, 7);
		CHECK_EQ(holder.reader.saved_with, 7u);

		Holder loaded;
		std::istringstream is(data);
		typename Ar::input ar(is);
		CHECK_EQ(ar.archive_version(), 0u);
		CHECK_EQ(ar.archive_version(7), 7u);
		CHECK_EQ(ar.archive_version(), 7u);
		ar(loaded);
		CHECK_EQ(loaded.reader.x, 42);
		CHECK_EQ(loaded.reader.loaded_with, 7u);
		calls.check<Holder>(1);
		calls.check<VersionReader>(1);
	}

	SUBCASE("a version newer than the current one loads as is") {
		const std::string data = save_holder<Ar>(holder, 9);

		Holder loaded;
		std::istringstream is(data);
		typename Ar::input ar(is);
		CHECK_EQ(ar.archive_version(4), 9u);
		ar(loaded);
		CHECK_EQ(loaded.reader.x, 42);
		CHECK_EQ(loaded.reader.loaded_with, 9u);
	}

	SUBCASE("an undeclared archive version is 0") {
		const std::string data = save_holder<Ar>(holder, std::nullopt);
		CHECK_EQ(holder.reader.saved_with, 0u);

		Holder loaded;
		std::istringstream is(data);
		typename Ar::input ar(is);
		ar(loaded);
		CHECK_EQ(loaded.reader.x, 42);
		CHECK_EQ(loaded.reader.loaded_with, 0u);
	}

	SUBCASE("a second declaration throws") {
		std::ostringstream os;
		{
			typename Ar::output ar(os);
			ar.archive_version(1);
			CHECK_THROWS_AS(ar.archive_version(2), vide::Exception);
			CHECK_EQ(ar.archive_version(), 1u);
		}

		std::istringstream is(std::move(os).str());
		typename Ar::input ar(is);
		ar.archive_version(1);
		CHECK_THROWS_AS(ar.archive_version(1), vide::Exception);
		CHECK_EQ(ar.archive_version(), 1u);
	}
}

TEST_CASE_TEMPLATE("archive_version is stored under its tag name", Ar, VIDE_TEXT_ARCHIVES) {
	const Holder holder;
	CHECK_NE(save_holder<Ar>(holder, 3).find(VIDE_ARCHIVE_VERSION_TAG_NAME), std::string::npos);
	CHECK_EQ(save_holder<Ar>(holder, std::nullopt).find(VIDE_ARCHIVE_VERSION_TAG_NAME), std::string::npos);
}
