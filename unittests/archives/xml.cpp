#include <vide/archives/xml.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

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

constexpr std::string_view declaration = R"(<?xml version="1.0" encoding="utf-8"?>)";

/// The archive content of value, unindented and without the declaration
template <typename T>
[[nodiscard]] std::string save_xml(const T& value, vide::XMLOutputArchive::Options options = {}) {
	options.indent = false;
	std::ostringstream os;
	{
		vide::XMLOutputArchive ar(os, options);
		ar(value);
	}
	const auto text = std::move(os).str();
	REQUIRE(text.starts_with(declaration));
	return text.substr(declaration.size());
}

/// Loads the child element named v of the root
template <typename T>
[[nodiscard]] T load_child(const std::string& elements) {
	std::istringstream is("<root>" + elements + "</root>");
	vide::XMLInputArchive ar(is);
	return ar.template nvp_load<T>("v");
}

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
		record_call<Archive>(this);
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

} // namespace -------------------------------------------------------------------------------------

TEST_CASE("xml layout") {
	CHECK_EQ(save_xml(Point{1, 2}), "<root><value0><x>1</x><value0>2</value0></value0></root>");
	CHECK_EQ(save_xml(std::vector<int>{1, 2}), R"(<root><value0 size="dynamic"><value0>1</value0><value1>2</value1></value0></root>)");
	CHECK_EQ(save_xml(std::string(" a<b ")), R"(<root><value0 xml:space="preserve"> a&lt;b </value0></root>)");
	CHECK_EQ(save_xml(std::u8string(u8" a<b ")), R"(<root><value0 xml:space="preserve"> a&lt;b </value0></root>)");
	CHECK_EQ(save_xml(true), "<root><value0>true</value0></root>");
	CHECK_EQ(save_xml(std::int8_t{-7}), "<root><value0>-7</value0></root>");
	CHECK_EQ(save_xml('c'), "<root><value0>c</value0></root>");
	CHECK_EQ(save_xml(char16_t{0x263A}), "<root><value0>9786</value0></root>");

	SUBCASE("floating point values take the shortest text that loads back exactly") {
		CHECK_EQ(save_xml(0.1), "<root><value0>0.1</value0></root>");
		CHECK_EQ(save_xml(0.1f), "<root><value0>0.1</value0></root>");
		CHECK_EQ(save_xml(std::float16_t(0.1f)), "<root><value0>0.1</value0></root>"); // Shortest in its own type, JSON widens to double
		CHECK_EQ(save_xml(std::bfloat16_t(0.1f)), "<root><value0>0.1</value0></root>");
		CHECK_EQ(save_xml(1e100), "<root><value0>1e+100</value0></root>");
		CHECK_EQ(save_xml(-std::numeric_limits<double>::infinity()), "<root><value0>-inf</value0></root>");
	}

	SUBCASE("markup characters are escaped, UTF-8 passes through") {
		const std::string text = "<a & \"b\" 'c'> \xC3\xA9 \xF0\x9F\x98\x80";
		CHECK_EQ(save_xml(text), "<root><value0>&lt;a &amp; &quot;b&quot; &apos;c&apos;&gt; \xC3\xA9 \xF0\x9F\x98\x80</value0></root>");
		check_roundtrip<XMLArchives>(text);
		check_roundtrip<XMLArchives>(std::u8string(text.begin(), text.end()));
	}

	SUBCASE("element names are kept, valid XML names only") {
		std::ostringstream os;
		{
			vide::XMLOutputArchive ar(os, {.indent = false});
			ar.nvp("a-b.c", 1).nvp("ns:x", 2).nvp("_x", 3).nvp("\xC3\xA9", 4);
		}
		CHECK_EQ(os.str(), std::string(declaration) + "<root><a-b.c>1</a-b.c><ns:x>2</ns:x><_x>3</_x><\xC3\xA9>4</\xC3\xA9></root>");

		std::istringstream is(os.str());
		vide::XMLInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<int>("\xC3\xA9"), 4);
		CHECK_EQ(ar.template nvp_load<int>("a-b.c"), 1);
	}

	SUBCASE("an empty archive is an empty root") {
		std::ostringstream os;
		{
			vide::XMLOutputArchive ar(os, {.indent = false});
		}
		CHECK_EQ(os.str(), std::string(declaration) + "<root/>");
		std::istringstream is(os.str());
		CHECK_NOTHROW(vide::XMLInputArchive{is});
	}
}

TEST_CASE("xml options") {
	CHECK_EQ(save_xml(0.123456, {.precision = 3}), "<root><value0>0.123</value0></root>");
	CHECK_EQ(save_xml(std::vector<int>{}, {.size_attributes = false}), "<root><value0/></root>");
	CHECK_EQ(save_xml(1.5, {.type_attributes = true}), "<root><value0>1.5</value0></root>"); // Values have none
	CHECK(save_xml(Point{}, {.type_attributes = true}).starts_with(R"(<root><value0 type=")"));
	CHECK(save_xml(std::string("a"), {.type_attributes = true}).starts_with(R"(<root><value0 type="std::)"));
	CHECK(save_xml(std::u8string(u8"a"), {.type_attributes = true}).starts_with(R"(<root><value0 type="std::)"));

	SUBCASE("indent") {
		std::ostringstream os;
		{
			vide::XMLOutputArchive ar(os);
			ar.nvp("v", 1);
		}
		CHECK_EQ(os.str(), std::string(declaration) + "\n<root>\n\t<v>1</v>\n</root>\n\n");
	}
}

TEST_CASE("xml values") {
	SUBCASE("long double loads back exactly") {
		check_roundtrip<XMLArchives>(1.0L / 3.0L);
		check_roundtrip<XMLArchives>(std::numeric_limits<long double>::max());
		check_roundtrip<XMLArchives>(std::numeric_limits<long double>::denorm_min());
	}

	SUBCASE("hand written data loads") {
		const auto points = load_child<std::vector<Point>>(R"(
				<v>
					<a><x> 1 </x><y>2</y></a>
					<b><x>3</x><y>4</y></b>
				</v>)");
		CHECK_EQ(points, std::vector<Point>{{1, 2}, {3, 4}});
	}

	SUBCASE("loading starts at the current position of the stream") {
		std::istringstream is("prefix<root><v>5</v></root>");
		is.seekg(6);
		vide::XMLInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<int>("v"), 5);
	}

	SUBCASE("input does not need to be seekable") {
		UnseekableBuffer buffer("<root><v>5</v></root>");
		std::istream is(&buffer);
		vide::XMLInputArchive ar(is);
		CHECK_EQ(ar.template nvp_load<int>("v"), 5);
	}

	SUBCASE("an exception while saving writes nothing") {
		std::ostringstream os;
		try {
			vide::XMLOutputArchive ar(os);
			ar.nvp("v", std::vector<Thrower>(1));
		} catch (const vide::Exception&) {}
		CHECK_EQ(os.str(), "");
	}
}

TEST_CASE("xml errors") {
	SUBCASE("malformed input") {
		CHECK_THROWS_WITH_AS((std::ignore = load_child<int>("<v>1</v")), "XML parse error at offset 14: expected >.", vide::Exception);
		std::istringstream is("<other/>");
		CHECK_THROWS_WITH_AS(vide::XMLInputArchive{is}, "XML root element <root> not found.", vide::Exception);
	}

	SUBCASE("missing values") {
		CHECK_THROWS_WITH_AS((std::ignore = load_child<int>("<w>1</w>")), "XML element <root> has no child named <v>.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<XMLArchives, int>("<root/>")), "XML element <root> has no more children to load.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load<XMLArchives, Point>("<root><p><x>1</x></p></root>")), "XML element <p> has no more children to load.", vide::Exception);
	}

	SUBCASE("invalid text") {
		CHECK_THROWS_WITH_AS((std::ignore = load_child<int>("<v>12abc</v>")), "XML element <v> text '12abc' is not a valid int.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<int>("<v>+1</v>")), "XML element <v> text '+1' is not a valid int.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<double>("<v></v>")), "XML element <v> text '' is not a valid double.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<bool>("<v>1</v>")), "XML element <v> text '1' is not a bool.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<char>("<v>ab</v>")), "XML element <v> text 'ab' is not a single char.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<int>("<v>" + std::string(100, '1') + "</v>")),
				"XML element <v> text '" + std::string(40, '1') + "...' is out of the range of int.", vide::Exception);
	}

	SUBCASE("integers out of range") {
		CHECK_EQ(load_child<std::uint8_t>("<v>255</v>"), 255);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<std::int8_t>("<v>300</v>")), "XML element <v> text '300' is out of the range of signed char.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<unsigned>("<v>-1</v>")), "XML element <v> text '-1' is not a valid unsigned int.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<char16_t>("<v>65536</v>")), "XML element <v> text '65536' is out of the range of char16_t.", vide::Exception);
	}

	SUBCASE("names that are not XML names") {
		for (const char* name : {"two words", "1st", "-x", "a<b", "a/b", "a=b", ""}) {
			CAPTURE(name);
			std::ostringstream os;
			vide::XMLOutputArchive ar(os);
			CHECK_THROWS_WITH_AS(ar.nvp(name, 1), ("XML archives cannot name an element \"" + std::string(name) + "\", it is not a valid XML name.").c_str(), vide::Exception);
		}
	}

	SUBCASE("strings with a NUL character") {
		CHECK_THROWS_WITH_AS((std::ignore = save<XMLArchives>(std::string("a\0b", 3))), "XML archives cannot store a string with a NUL character.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = save<XMLArchives>(std::u8string(u8"a\0b", 3))), "XML archives cannot store a string with a NUL character.", vide::Exception);
	}

	SUBCASE("std::u8string has to be valid UTF-8, std::string is stored byte for byte") {
		const std::u8string ill_formed = {u8'a', u8'b', char8_t{0xC0}, char8_t{0x80}};
		CHECK_THROWS_WITH_AS((std::ignore = save<XMLArchives>(ill_formed)),
				"XML archives cannot store a std::u8string that is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
		CHECK_THROWS_WITH_AS((std::ignore = load_child<std::u8string>("<v>ab\xC0\x80</v>")),
				"XML element <v> text is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
		// The parser expands a character reference to a surrogate as it is
		CHECK_THROWS_WITH_AS((std::ignore = load_child<std::u8string>("<v>a&#xD800;</v>")),
				"XML element <v> text is not valid UTF-8. Ill-formed sequence at byte 1.", vide::Exception);
		check_roundtrip<XMLArchives>(std::string("ab\xC0\x80"));
	}
}
