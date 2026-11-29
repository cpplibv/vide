#include <vide/exception.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_tuple.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/for_each_type.hpp"
#include "common/random.hpp"
#include "common/reserve_budget.hpp"
#include "common/roundtrip.hpp"


TEST_CASE_TEMPLATE("std::basic_string", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();

	SUBCASE("char") {
		check_roundtrip<Ar>(random_basic_string<char>(gen));
	}

	SUBCASE("char8_t") {
		check_roundtrip<Ar>(random_basic_string<char8_t>(gen));
		check_roundtrip<Ar>(std::u8string(u8"\u00E9 \U0001F600 text"));
	}

	SUBCASE("into a non-empty string") {
		check_load_over<Ar>(random_basic_string<char>(gen), std::string(100, 'x'));
		check_load_over<Ar>(std::string("ab"), random_basic_string<char>(gen));
		check_load_over<Ar>(random_basic_string<char8_t>(gen), std::u8string(100, u8'x'));
		check_load_over<Ar>(random_basic_string<char32_t>(gen), std::u32string(100, U'x'));
		check_load_over<Ar>(std::tuple{ReserveBudgetSpender{}, random_basic_string<char32_t>(gen)},
				std::tuple{ReserveBudgetSpender{}, std::u32string(3, U'x')});
	}

	SUBCASE("empty") {
		check_roundtrip<Ar>(std::string{});
		check_roundtrip<Ar>(std::string(""));
		check_roundtrip<Ar>(std::u8string{});
	}
}

// Same data in every archive, so either type loads what the other saved
TEST_CASE_TEMPLATE("std::string and std::u8string", Ar, VIDE_ALL_ARCHIVES) {
	const std::u8string utf8 = u8"\u00E9 \U0001F600 text";
	const std::string narrow(utf8.begin(), utf8.end());
	CHECK_EQ(load<Ar, std::u8string>(save<Ar>(narrow)), utf8);
	CHECK_EQ(load<Ar, std::string>(save<Ar>(utf8)), narrow);
}

// Saved as a std::string, the bytes load; as a std::u8string, they have to be valid UTF-8
TEST_CASE_TEMPLATE("std::u8string that is not valid UTF-8", Ar, VIDE_ALL_ARCHIVES) {
	const std::string bytes = "ab\xC0\x80";
	const std::u8string ill_formed(bytes.begin(), bytes.end());
	CHECK_THROWS_AS((std::ignore = save<Ar>(ill_formed)), vide::Exception);
	CHECK_THROWS_AS((std::ignore = load<Ar, std::u8string>(save<Ar>(bytes))), vide::Exception);
	check_roundtrip<Ar>(bytes);
}

// The message of the serializer; JSON and XML name themselves in theirs
TEST_CASE_TEMPLATE("std::u8string that is not valid UTF-8 in binary", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	const std::string bytes = "ab\xC0\x80";
	const std::u8string ill_formed(bytes.begin(), bytes.end());
	CHECK_THROWS_WITH_AS((std::ignore = save<Ar>(ill_formed)), "std::u8string is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
	CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::u8string>(save<Ar>(bytes))), "std::u8string is not valid UTF-8. Ill-formed sequence at byte 2.", vide::Exception);
}

// Text archives store them as arrays of numbers: only char and char8_t strings are text
TEST_CASE_TEMPLATE("std::basic_string of wide and unicode characters", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();
	check_roundtrip<Ar>(random_basic_string<wchar_t>(gen));
	check_roundtrip<Ar>(random_basic_string<char16_t>(gen));
	check_roundtrip<Ar>(random_basic_string<char32_t>(gen));
}

// Text archives load wide strings character by character then; binary ones in one block either way
TEST_CASE_TEMPLATE("std::basic_string after the reserve budget is spent", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();
	check_roundtrip<Ar>(std::tuple{
			ReserveBudgetSpender{},
			random_basic_string<wchar_t>(gen),
			random_basic_string<char16_t>(gen),
			random_basic_string<char32_t>(gen)});
}

TEST_CASE_TEMPLATE("std::basic_string truncated data", Ar, VIDE_ALL_ARCHIVES) {
	auto gen = test_rng();
	for_each_type<char, wchar_t, char8_t, char16_t, char32_t>([&]<typename C> {
		const std::string data = save<Ar>(random_basic_string<C>(gen));
		// Trailing whitespace of text is no content; every byte of binary data is
		const std::size_t content_size = Ar::input::is_text_archive ? data.find_last_not_of(" \t\r\n") + 1 : data.size();
		for (std::size_t length = 0; length < content_size; ++length) {
			CAPTURE(length);
			CHECK_THROWS_AS((std::ignore = load<Ar, std::basic_string<C>>(data.substr(0, length))), vide::Exception);
		}
	});
}

TEST_CASE_TEMPLATE("std::basic_string with a forged size", Ar, VIDE_ALL_BINARY_ARCHIVES) {
	for_each_type<char, wchar_t, char8_t, char16_t, char32_t>([&]<typename C> {
		const auto data = forged_size_data<Ar>(forged_size, C{'A'});
		CHECK_THROWS_AS((std::ignore = load<Ar, std::basic_string<C>>(data)), vide::Exception);
	});
}

// XML keeps leading and trailing whitespace and escapes markup characters (upstream issue 109)

TEST_CASE("xml string whitespace and markup") {
	for (const char* text : {"some text", "some text ", " some text", " some text ", "  ", "    text    ", " ]]> ",
			" &gt; > ]]> ", " < <]>] &lt; ", " &amp; &   "}) {
		CAPTURE(text);
		check_roundtrip<XMLArchives>(std::string(text));
		const std::string_view view(text);
		check_roundtrip<XMLArchives>(std::u8string(view.begin(), view.end()));
	}
}

TEST_CASE("xml char whitespace and markup") {
	for (const char c : {' ', '\t', '\n', '\r', '&', '>', '<', '\'', '"', '!', '|'}) {
		CAPTURE(c);
		check_roundtrip<XMLArchives>(c);
		check_roundtrip<XMLArchives>(static_cast<std::uint8_t>(c));
		check_roundtrip<XMLArchives>(static_cast<std::int8_t>(c));
	}
}

TEST_CASE("xml strings in sequence") {
	// One archive, so each value meets the state the previous one left
	const std::tuple<std::string, std::string, std::string, std::string, std::string, std::string, std::string> strings{
			"some text", " some text", " some text ", "Long text without ws at the end", "some text ", " some text",
			" some text "};
	CHECK_EQ(roundtrip<XMLArchives>(strings), strings);
}
