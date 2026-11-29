#include <vide/archives/json.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <istream>
#include <limits>
#include <sstream>
#include <stdfloat>
#include <streambuf>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"
#include "common/serialization_calls.hpp"


namespace { // -------------------------------------------------------------------------------------

[[nodiscard]] std::string without_whitespace(std::string text) {
	std::erase_if(text, [](unsigned char c) { return std::isspace(c); });
	return text;
}

/// Saves the values, the first named, the rest unnamed
template <typename... Ts>
[[nodiscard]] std::string save_json(const vide::JSONOutputArchive::Options& options, const char* name, const Ts&... values) {
	std::ostringstream os;
	{
		vide::JSONOutputArchive ar(os, options);
		(ar.nvp(name, values), ...);
	}
	return std::move(os).str();
}

/// Loads the member named "v" of the JSON text
template <typename T>
[[nodiscard]] T load_member(const std::string& text) {
	std::istringstream is(text);
	vide::JSONInputArchive ar(is);
	return ar.template nvp_load<T>("v");
}

/// Output that takes Capacity bytes, then refuses the rest
template <std::size_t Capacity>
class FixedBuffer : public std::streambuf {
	std::array<char, Capacity> storage{};

public:
	FixedBuffer() {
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

struct Point {
	int x = 0;
	int y = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("x", x);
		ar(y);
	}

	bool operator==(const Point&) const = default;
};

struct Thrower {
	template <class Archive>
	void save(Archive&) const {
		throw vide::Exception("Thrower");
	}

	template <class Archive>
	void load(Archive&) {}
};

/// Calls size_tag() after a value: JSON has decided on an object by then
struct LateSizeTag {
	template <class Archive>
	void save(Archive& ar) const {
		ar(1);
		ar.size_tag(0);
	}

	template <class Archive>
	void load(Archive&) {}
};

/// Names the elements of its array
struct NamedElements {
	std::vector<int> values;

	template <class Archive>
	void save(Archive& ar) const {
		record_call<Archive>(this);
		ar.size_tag(values.size());
		for (const int& value : values)
			ar.nvp("element", value);
	}

	template <class Archive>
	void load(Archive& ar) {
		record_call<Archive>(this);
		values.resize(ar.size_tag());
		for (int& value : values)
			ar.nvp("element", value);
	}

	bool operator==(const NamedElements&) const = default;
};

} // namespace -------------------------------------------------------------------------------------

TEST_CASE("json layout") {
	const auto json = [](const auto& value) { return without_whitespace(save<JSONArchives>(value)); };

	CHECK_EQ(json(Point{1, 2}), R"({"value0":{"x":1,"value0":2}})");
	CHECK_EQ(json(std::vector<int>{1, 2, 3}), R"({"value0":[1,2,3]})");
	CHECK_EQ(json(std::vector<int>{}), R"({"value0":[]})");
	CHECK_EQ(json(std::string("text")), R"({"value0":"text"})");
	CHECK_EQ(json(std::u8string(u8"text")), R"({"value0":"text"})");
	CHECK_EQ(json(true), R"({"value0":true})");
	CHECK_EQ(json(-7), R"({"value0":-7})");
	CHECK_EQ(json(std::numeric_limits<std::uint64_t>::max()), R"({"value0":18446744073709551615})");
	CHECK_EQ(json(0.1), R"({"value0":0.1})");
	CHECK_EQ(json(std::numeric_limits<double>::infinity()), R"({"value0":Infinity})");

	SUBCASE("long double is a string to keep its precision") {
		CHECK_EQ(json(0.5L), R"({"value0":"0.5"})");
	}

	SUBCASE("extended floating point is a number, widened to double") {
		CHECK_EQ(json(std::float16_t(0.5f)), R"({"value0":0.5})");
		CHECK_EQ(json(std::bfloat16_t(0.5f)), R"({"value0":0.5})");
		CHECK_EQ(json(std::float16_t(0.1f)), R"({"value0":0.0999755859375})");
	}

	SUBCASE("a container at the root makes the root an array") {
		std::stringstream ss;
		{
			vide::JSONOutputArchive ar(ss);
			ar.size_tag(2);
			ar(1)(2);
		}
		CHECK_EQ(without_whitespace(ss.str()), "[1,2]");

		vide::JSONInputArchive ar(ss);
		CHECK_EQ(ar.size_tag(), 2);
		CHECK_EQ(ar.template load<int>(), 1);
		CHECK_EQ(ar.template load<int>(), 2);
	}

	SUBCASE("an empty archive is an empty object") {
		std::ostringstream os;
		{
			vide::JSONOutputArchive ar(os);
		}
		CHECK_EQ(os.str(), "{}");
		std::istringstream is(os.str());
		CHECK_NOTHROW(vide::JSONInputArchive{is});
	}
}

TEST_CASE("json options") {
	CHECK_EQ(save_json({}, "v", 1), "{\n    \"v\": 1\n}");
	CHECK_EQ(save_json({.indent_char = '\t', .indent_length = 1}, "v", 1), "{\n\t\"v\": 1\n}");
	CHECK_EQ(save_json({.indent_length = 0}, "v", 1), "{\n\"v\": 1\n}");
	CHECK_EQ(without_whitespace(save_json({.max_decimal_places = 2}, "v", 3.14159)), R"({"v":3.14})");
}

TEST_CASE("json values") {
	SUBCASE("strings escape quotes, backslashes and control characters, UTF-8 passes through") {
		const std::string text = "\"q\" \\ \n\t\x01 \xC3\xA9 \xF0\x9F\x98\x80";
		CHECK_EQ(save_json({}, "v", text), "{\n    \"v\": \"\\\"q\\\" \\\\ \\n\\t\\u0001 \xC3\xA9 \xF0\x9F\x98\x80\"\n}");
		check_roundtrip<JSONArchives>(text);
		check_roundtrip<JSONArchives>(std::u8string(text.begin(), text.end()));
	}

	SUBCASE("escaped characters load as UTF-8") {
		CHECK_EQ(load_member<std::u8string>(R"({"v": "\u00e9 \ud83d\ude00"})"), u8"\u00E9 \U0001F600");
	}

	SUBCASE("std::u8string has to be valid UTF-8, std::string is stored byte for byte") {
		const std::u8string ill_formed = {u8'a', u8'b', char8_t{0xC0}, char8_t{0x80}};
		CHECK_THROWS_WITH_AS((std::ignore = save<JSONArchives>(ill_formed)),
				"JSON archives cannot store a std::u8string that is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<std::u8string>("{\"v\": \"ab\xC0\x80\"}")),
				"JSON string is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
		check_roundtrip<JSONArchives>(std::string("ab\xC0\x80"));
	}

	SUBCASE("strings keep their NUL characters") {
		check_roundtrip<JSONArchives>(std::string("a\0b\0", 4));
		check_roundtrip<JSONArchives>(std::u8string(u8"a\0b\0", 4));
	}

	SUBCASE("non-finite floating point values") {
		CHECK_EQ(roundtrip<JSONArchives>(std::numeric_limits<double>::infinity()), std::numeric_limits<double>::infinity());
		CHECK_EQ(roundtrip<JSONArchives>(-std::numeric_limits<float>::infinity()), -std::numeric_limits<float>::infinity());
		CHECK(std::isnan(roundtrip<JSONArchives>(std::numeric_limits<double>::quiet_NaN())));
	}

	SUBCASE("an integer loads as a floating point value") {
		CHECK_EQ(load_member<double>(R"({"v": 3})"), 3.0);
	}

	SUBCASE("array elements are unnamed, names given to them are ignored") {
		const NamedElements value{{4, 5, 6}};
		CHECK_EQ(without_whitespace(save<JSONArchives>(value)), R"({"value0":[4,5,6]})");
		check_roundtrip<JSONArchives, NamedElements>(value);
	}

	SUBCASE("hand written data loads") {
		std::istringstream is(R"({"count": 2, "points": [{"x": 1, "value0": 2}, {"x": 3, "value0": 4}]})");
		vide::JSONInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<std::vector<Point>>("points"), std::vector<Point>{{1, 2}, {3, 4}});
		CHECK_EQ(ar.template nvp_load<int>("count"), 2);
	}
}

TEST_CASE("json streams") {
	SUBCASE("input does not need to be seekable") {
		UnseekableBuffer buffer(R"({"v": 5})");
		std::istream is(&buffer);
		vide::JSONInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<int>("v"), 5);
	}

	SUBCASE("loading starts at the current position of the stream") {
		std::istringstream is(R"(prefix{"v": 5})");
		is.seekg(6);
		vide::JSONInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<int>("v"), 5);
	}
}

TEST_CASE("json output") {
	SUBCASE("a full output stream throws") {
		FixedBuffer<3> buffer;
		std::ostream os(&buffer);
		vide::JSONOutputArchive ar(os);
		CHECK_THROWS_WITH_AS(ar.nvp("v", 1), "Failed to write to the JSON output stream.", vide::Exception);
	}

	SUBCASE("an exception while saving leaves the output unclosed, so it does not load") {
		std::ostringstream os;
		try {
			vide::JSONOutputArchive ar(os);
			ar.nvp("v", std::vector<Thrower>(1));
		} catch (const vide::Exception&) {}
		CHECK_EQ(without_whitespace(os.str()), R"({"v":[)");
		CHECK_THROWS_AS((std::ignore = load_member<std::vector<int>>(os.str())), vide::Exception);
	}
}

TEST_CASE("json errors") {
	SUBCASE("malformed input") {
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>("")), "JSON parse error at offset 0: The document is empty.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>(R"({"v": 1,})")), "JSON parse error at offset 8: Missing a name for object member.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>("5")), "JSON root is a number, not an object or an array.", vide::Exception);
	}

	SUBCASE("deeply nested input") {
		const std::string nested = std::string(1'000'000, '[') + std::string(1'000'000, ']');
		std::istringstream is(nested);
		vide::JSONInputArchive ar(is);
		CHECK_THROWS_WITH_AS((std::ignore = ar.template load<int>()), "Expected JSON integer, found an array.", vide::Exception);
	}

	SUBCASE("missing values") {
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>(R"({"w": 1})")), R"(JSON object has no member named "v".)", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, int>("{}")), "JSON object has no more values to load.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, Point>(R"({"value0": {"x": 1}})")), "JSON object has no more values to load.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<JSONArchives, int>("[]")), "JSON array has no more values to load.", vide::Exception);
	}

	SUBCASE("values of the wrong type") {
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>(R"({"v": "1"})")), "Expected JSON integer, found a string.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>(R"({"v": 1.5})")), "Expected JSON integer, found a number.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<int>(R"({"v": true})")), "Expected JSON integer, found a bool.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<bool>(R"({"v": 1})")), "Expected JSON bool, found a number.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<double>(R"({"v": null})")), "Expected JSON number, found null.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<std::string>(R"({"v": {}})")), "Expected JSON string, found an object.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<std::u8string>(R"({"v": [1]})")), "Expected JSON string, found an array.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<Point>(R"({"v": 1})")), "Expected JSON object or array, found a number.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<long double>(R"({"v": 1.5})")), "Expected JSON string, found a number.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<long double>(R"({"v": "1.5x"})")), "JSON string '1.5x' is not a valid long double.", vide::Exception);
	}

	SUBCASE("integers out of range") {
		CHECK_EQ(load_member<std::int8_t>(R"({"v": -128})"), -128);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<std::int8_t>(R"({"v": 300})")), "JSON integer 300 is out of the range of signed char.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<unsigned>(R"({"v": -1})")), "JSON integer -1 is out of the range of unsigned int.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_member<std::int64_t>(R"({"v": 18446744073709551615})")), "JSON integer 18446744073709551615 is out of the range of " +
				std::string(vide::util::type_name<std::int64_t>) + ".", vide::Exception);
	}

	SUBCASE("size_tag() after another value of its node") {
		CHECK_THROWS_WITH_AS((std::ignore = save<JSONArchives>(LateSizeTag{})), "JSON archives need ar.size_tag() before any other value of its node.", vide::Exception);
	}
	SUBCASE("misuse caught by an assertion of RapidJSON") { // A vide::Exception like any other
		std::ostringstream os;
		CHECK_THROWS_WITH_AS(vide::JSONOutputArchive(os, {.indent_char = 'x'}), "rapidjson internal assertion failure: "
				"indentChar == ' ' || indentChar == '\\t' || indentChar == '\\n' || indentChar == '\\r'", vide::RapidJSONException);
		CHECK_THROWS_AS(vide::JSONOutputArchive(os, {.indent_char = 'x'}), vide::Exception);
	}
}
