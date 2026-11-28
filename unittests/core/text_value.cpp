//

#include <vide/details/text_value.hpp>

#include <clocale>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>

#include <doctest/doctest.h>


namespace { // -------------------------------------------------------------------------------------

/// Sets the C locale to the first available of names, restores the previous one on destruction
class ScopedLocale {
	std::string previous;
	bool active = false;

public:
	explicit ScopedLocale(std::initializer_list<const char*> names) :
		previous(std::setlocale(LC_ALL, nullptr)) {
		for (const char* name : names)
			if (std::setlocale(LC_ALL, name) != nullptr) {
				active = true;
				break;
			}
	}

	~ScopedLocale() {
		std::setlocale(LC_ALL, previous.c_str());
	}

	[[nodiscard]] bool available() const {
		return active;
	}
};

/// value -> to_text -> parse gives back exactly value
template <typename Parse>
void check_exact(long double value, Parse parse) {
	const auto text = vide::detail::to_text(value);
	CAPTURE(std::string(text.view()));
	long double loaded = 0;
	REQUIRE_EQ(parse(text.view(), loaded), std::errc{});
	CHECK_EQ(loaded, value);
}

const auto from_text = [](std::string_view text, long double& value) { return vide::detail::from_text(text, value); };
const auto via_strtold = [](std::string_view text, long double& value) { return vide::detail::long_double_from_text(text, value); };

void check_long_double_parser(const auto& parse) {
	using limits = std::numeric_limits<long double>;
	for (const long double value : {1.0L / 3.0L, 0.1L, -2.5L, 0.0L, limits::max(), limits::lowest(), limits::min(), limits::denorm_min(), limits::infinity()})
		check_exact(value, parse);

	long double value = 7;
	CHECK_EQ(parse("1e99999", value), std::errc::result_out_of_range);
	CHECK_EQ(parse("1e-99999", value), std::errc::result_out_of_range);
	CHECK_EQ(parse("1.5x", value), std::errc::invalid_argument);
	CHECK_EQ(parse("+1", value), std::errc::invalid_argument);
	CHECK_EQ(parse(" 1", value), std::errc::invalid_argument);
	CHECK_EQ(parse("1,5", value), std::errc::invalid_argument);
	CHECK_EQ(parse("", value), std::errc::invalid_argument);
	CHECK_EQ(value, 7);
}

} // namespace -------------------------------------------------------------------------------------

// from_text is std::from_chars where it is exact for long double; long_double_from_text replaces it elsewhere (MinGW)
// and runs here on every platform

TEST_CASE("long double text") {
	SUBCASE("from_text") {
		check_long_double_parser(from_text);
	}

	SUBCASE("strtold fallback") {
		check_long_double_parser(via_strtold);
	}

	SUBCASE("strtold fallback under a locale with a decimal comma") {
		const ScopedLocale locale({"de_DE.UTF-8", "de_DE", "de-DE", "German"});
		if (!locale.available()) {
			MESSAGE("No locale with a decimal comma installed, skipped");
			return;
		}
		REQUIRE_EQ(std::string_view(std::localeconv()->decimal_point), ",");
		check_long_double_parser(via_strtold);
	}
}
