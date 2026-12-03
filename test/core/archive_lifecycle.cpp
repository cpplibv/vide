#include <vide/type/memory.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <utility>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


namespace { // -------------------------------------------------------------------------------------

/// Versioned on purpose: a document that leans on the one before it lacks the class version
struct Item {
	static constexpr std::uint32_t serialize_class_version = 1;

	int x = 0;

	template <class Archive>
	void serialize(Archive& ar, std::uint32_t) {
		record_call<Archive>(this);
		ar.nvp("x", x);
	}

	bool operator==(const Item&) const = default;
};

/// Leaves its node open: writes a value, then throws
struct Thrower {
	template <class Archive>
	void save(Archive& ar) const {
		ar(1);
		throw vide::Exception("Thrower");
	}

	template <class Archive>
	void load(Archive&) {}
};

/// Calls finish() on the archive it is saved to, from inside its own node
struct FinishInside {
	template <class Archive>
	void save(Archive& ar) const {
		ar.finish();
	}

	template <class Archive>
	void load(Archive&) {}
};

/// Output that takes capacity bytes, then refuses the rest
class LimitedBuffer : public std::streambuf {
	std::string storage;

public:
	explicit LimitedBuffer(std::size_t capacity) :
		storage(capacity, '\0') {
		setp(storage.data(), storage.data() + storage.size());
	}
};

/// Readable, but tellg() and seekg() fail, like on a pipe
class UnseekableBuffer : public std::streambuf {
	std::string content;

public:
	explicit UnseekableBuffer(std::string content) :
		content(std::move(content)) {
		setg(this->content.data(), this->content.data(), this->content.data() + this->content.size());
	}
};

/// Two documents through one output archive, reset in between; both hold the same pointee and declare an archive
/// version, so the second loads on its own only if the reset forgot the first
template <typename Ar>
[[nodiscard]] std::pair<std::string, std::string> save_two_documents(const std::shared_ptr<Item>& shared) {
	std::ostringstream os;
	typename Ar::output ar(os);
	ar.archive_version(1);
	ar(shared);
	ar.finish();
	std::string first = os.str();

	os.str({});
	ar.reset(os);
	CHECK_EQ(ar.archive_version(), 0u);
	CHECK_EQ(ar.archive_version(2), 2u);
	ar(shared);
	ar.finish();
	return {std::move(first), os.str()};
}

} // namespace -------------------------------------------------------------------------------------

TEST_CASE_TEMPLATE("finish", Ar, VIDE_BINARY_ARCHIVES, VIDE_TEXT_ARCHIVES) {
	const Item item{7};

	SUBCASE("the output is complete while the archive lives, the destructor adds nothing") {
		const CallLog calls;
		std::ostringstream os;
		std::string finished;
		{
			typename Ar::output ar(os);
			ar(item);
			ar.finish();
			finished = os.str();
			CHECK_EQ(load<Ar, Item>(finished), item);
			ar.finish();
		}
		CHECK_EQ(os.str(), finished);
		calls.check<Item>(1);
	}

	SUBCASE("pending deferments are serialized, each once") {
		const CallLog calls;
		const Item other{8};
		std::ostringstream os;
		{
			typename Ar::output ar(os);
			ar.defer(item);
			ar.serializeDeferments();
			ar.defer(other);
			ar.finish();
		}

		Item loaded;
		Item loadedOther;
		std::istringstream is(os.str());
		typename Ar::input ar(is);
		ar.defer(loaded);
		ar.serializeDeferments();
		ar.defer(loadedOther);
		ar.finish();
		CHECK_EQ(loaded, item);
		CHECK_EQ(loadedOther, other);
		calls.check<Item>(2);
	}
}

TEST_CASE_TEMPLATE("finish of text archives", Ar, VIDE_TEXT_ARCHIVES) {
	const Item item{7};

	SUBCASE("values after finish throw until reset") {
		std::ostringstream os;
		typename Ar::output ar(os);
		ar.finish();
		CHECK_THROWS_WITH_AS(ar(item), doctest::Contains("reset it before the next value"), vide::Exception);
		CHECK_THROWS_WITH_AS(ar.size_tag(1), doctest::Contains("reset it before the next value"), vide::Exception);

		ar.reset(os);
		ar(item);
		ar.finish();
	}

	SUBCASE("finish inside a value throws") {
		std::ostringstream os;
		typename Ar::output ar(os);
		CHECK_THROWS_WITH_AS(ar(FinishInside{}), doctest::Contains("cannot finish inside a value"), vide::Exception);
	}

	SUBCASE("a failed write throws") {
		LimitedBuffer buffer(save<Ar>(item).size() - 1);
		std::ostream os(&buffer);
		typename Ar::output ar(os);
		ar(item);
		CHECK_THROWS_AS(ar.finish(), vide::Exception);
	}

	SUBCASE("without finish the destructor swallows a failed write") {
		LimitedBuffer buffer(save<Ar>(item).size() - 1);
		std::ostream os(&buffer);
		typename Ar::output ar(os);
		ar(item);
	}
}

TEST_CASE_TEMPLATE("reset", Ar, VIDE_BINARY_ARCHIVES, VIDE_TEXT_ARCHIVES) {
	const auto shared = std::make_shared<Item>(Item{5});
	const auto [first, second] = save_two_documents<Ar>(shared);

	SUBCASE("documents saved one after the other load on their own") {
		for (const auto& [data, version] : {std::pair{first, 1u}, std::pair{second, 2u}}) {
			std::istringstream is(data);
			typename Ar::input ar(is);
			CHECK_EQ(ar.archive_version(version), version);
			std::shared_ptr<Item> loaded;
			ar(loaded);
			REQUIRE(loaded);
			CHECK_EQ(*loaded, *shared);
		}
	}

	SUBCASE("an input archive loads the next document from its stream") {
		std::istringstream is(first);
		typename Ar::input ar(is);
		CHECK_EQ(ar.archive_version(1), 1u);
		std::shared_ptr<Item> loadedFirst;
		ar(loadedFirst);

		is.str(second);
		ar.reset(is);
		CHECK_EQ(ar.archive_version(), 0u);
		CHECK_EQ(ar.archive_version(2), 2u);
		std::shared_ptr<Item> loadedSecond;
		ar(loadedSecond);

		REQUIRE(loadedFirst);
		REQUIRE(loadedSecond);
		CHECK_NE(loadedFirst, loadedSecond);
		CHECK_EQ(*loadedFirst, *shared);
		CHECK_EQ(*loadedSecond, *shared);
	}

	SUBCASE("an unfinished document is dropped as it is") {
		const Item item{7};
		std::ostringstream os;
		typename Ar::output ar(os);
		CHECK_THROWS_WITH_AS(ar(Thrower{}), "Thrower", vide::Exception);
		const std::string dropped = os.str();

		ar.reset(os);
		CHECK_EQ(os.str(), dropped);
		ar(item);
		ar.finish();
		CHECK_EQ(os.str(), dropped + save<Ar>(item));
	}

	SUBCASE("an archive continues on another stream") {
		const Item item{7};
		const Item other{8};
		std::ostringstream firstOutput;
		std::ostringstream secondOutput;
		{
			typename Ar::output ar(firstOutput);
			ar(item);
			ar.finish();
			ar.reset(secondOutput);
			ar(other);
		}
		CHECK_EQ(firstOutput.str(), save<Ar>(item));
		CHECK_EQ(secondOutput.str(), save<Ar>(other));

		std::istringstream firstInput(firstOutput.str());
		std::istringstream secondInput(secondOutput.str());
		typename Ar::input ar(firstInput);
		CHECK_EQ(ar.template load<Item>(), item);
		ar.reset(secondInput);
		CHECK_EQ(ar.template load<Item>(), other);
	}
}

TEST_CASE_TEMPLATE("a failed reset leaves nothing to load", Ar, VIDE_TEXT_ARCHIVES) {
	const Item item{7};
	std::istringstream is(save<Ar>(item));
	typename Ar::input ar(is);

	is.str("not a document");
	CHECK_THROWS_WITH_AS(ar.reset(is), doctest::Contains("parse error"), vide::Exception);
	Item loaded;
	CHECK_THROWS_AS(ar(loaded), vide::Exception);
	CHECK_THROWS_AS(ar.nvp("x", loaded), vide::Exception);

	is.str(save<Ar>(item));
	ar.reset(is);
	ar(loaded);
	CHECK_EQ(loaded, item);
}

TEST_CASE_TEMPLATE("a failed binary reset leaves the archive as it was", Ar, VIDE_BINARY_ARCHIVES) {
	const Item item{7};
	std::istringstream is(save<Ar>(item));
	typename Ar::input ar(is);

	UnseekableBuffer buffer(save<Ar>(item));
	std::istream unseekable(&buffer);
	CHECK_THROWS_AS(ar.reset(unseekable), vide::Exception);
	CHECK_EQ(ar.template load<Item>(), item);
}
