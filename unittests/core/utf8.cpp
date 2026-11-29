#include <vide/details/utf8.hpp>

#include <string_view>

#include <doctest/doctest.h>


using vide::detail::valid_utf8_length;

TEST_CASE("utf8 well-formed") {
	for (const std::string_view text : {
			std::string_view(""),
			std::string_view("plain ASCII"),
			std::string_view("a\0b", 3),
			std::string_view("\xC2\x80 \xDF\xBF"), // U+0080 U+07FF
			std::string_view("\xE0\xA0\x80 \xED\x9F\xBF \xEE\x80\x80 \xEF\xBF\xBF"), // U+0800 U+D7FF U+E000 U+FFFF
			std::string_view("\xF0\x90\x80\x80 \xF4\x8F\xBF\xBF"), // U+10000 U+10FFFF
			std::string_view("\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80")}) {
		CAPTURE(text);
		CHECK_EQ(valid_utf8_length(text), text.size());
	}
}

TEST_CASE("utf8 ill-formed") {
	SUBCASE("offset of the first ill-formed sequence") {
		CHECK_EQ(valid_utf8_length("a\xC3\xA9\xFF"), 3);
		CHECK_EQ(valid_utf8_length("\xFF" "abc"), 0);
		CHECK_EQ(valid_utf8_length("ab\xC0\x80" "cd\xFF"), 2);
	}

	SUBCASE("bytes that start no sequence") {
		CHECK_EQ(valid_utf8_length("a\x80"), 1); // A lone continuation
		CHECK_EQ(valid_utf8_length("a\xBF"), 1);
		CHECK_EQ(valid_utf8_length("a\xC0\x80"), 1); // Overlong U+0000
		CHECK_EQ(valid_utf8_length("a\xC1\xBF"), 1);
		CHECK_EQ(valid_utf8_length("a\xF5\x80\x80\x80"), 1); // Past U+10FFFF
		CHECK_EQ(valid_utf8_length("a\xFF"), 1);
	}

	SUBCASE("second byte out of range") {
		CHECK_EQ(valid_utf8_length("a\xC2\x7F"), 1);
		CHECK_EQ(valid_utf8_length("a\xC2\xC0"), 1);
		CHECK_EQ(valid_utf8_length("a\xE0\x9F\xBF"), 1); // Overlong U+07FF
		CHECK_EQ(valid_utf8_length("a\xED\xA0\x80"), 1); // Surrogate U+D800
		CHECK_EQ(valid_utf8_length("a\xED\xBF\xBF"), 1); // Surrogate U+DFFF
		CHECK_EQ(valid_utf8_length("a\xF0\x8F\xBF\xBF"), 1); // Overlong U+FFFF
		CHECK_EQ(valid_utf8_length("a\xF4\x90\x80\x80"), 1); // U+110000
	}

	SUBCASE("later bytes that do not continue") {
		CHECK_EQ(valid_utf8_length("a\xE2\x82" "b"), 1);
		CHECK_EQ(valid_utf8_length("a\xE2\x82\xC0"), 1);
		CHECK_EQ(valid_utf8_length("a\xF0\x9F\x98" "b"), 1);
		CHECK_EQ(valid_utf8_length("a\xF0\x9F" "bc"), 1);
	}

	SUBCASE("truncated sequences") {
		CHECK_EQ(valid_utf8_length("a\xC3"), 1);
		CHECK_EQ(valid_utf8_length("a\xE2\x82"), 1);
		CHECK_EQ(valid_utf8_length("a\xF0\x9F\x98"), 1);
	}
}
