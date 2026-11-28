#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <cerrno>
#include <charconv>
#include <clocale>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>


namespace vide::detail { // -----------------------------------------------------------------------

// Value text of the text archives. std::to_chars and std::from_chars on purpose: independent of the locale,
// and floating point text loads back exactly

/// Text short enough for a buffer on the stack
template <std::size_t Capacity>
struct ShortText {
	std::array<char, Capacity> chars;
	std::size_t size = 0;

	[[nodiscard]] constexpr std::string_view view() const {
		return {chars.data(), size};
	}
};

/// Standard integer type of the same size and signedness: char16_t -> unsigned short. The character types are
/// not integer types for std::to_chars, std::from_chars and std::in_range
template <std::integral T>
using text_integer_t = std::conditional_t<std::is_signed_v<T>, std::make_signed_t<T>, std::make_unsigned_t<T>>;

/// Holds any arithmetic value: the longest is a negative long double or float128 in scientific form
constexpr inline std::size_t max_number_length = 64;

/// Name of the index-th unnamed value of a node: 3 -> "value3"
[[nodiscard]] inline ShortText<16> unnamed_name(std::uint32_t index) {
	static constexpr std::string_view prefix = "value";
	ShortText<16> text;
	std::ranges::copy(prefix, text.chars.begin());
	const auto end = std::to_chars(text.chars.data() + prefix.size(), text.chars.data() + text.chars.size(), index).ptr;
	text.size = static_cast<std::size_t>(end - text.chars.data());
	return text;
}

/// Text of an integer or floating point value. Floating point takes the shortest text that loads back exactly,
/// or precision significant digits when it is positive (capped at max_digits10, more digits carry nothing)
template <class T>
		requires std::is_arithmetic_v<T> && (!std::same_as<T, bool>)
[[nodiscard]] ShortText<max_number_length> to_text(T value, int precision = 0) {
	ShortText<max_number_length> text;
	char* const first = text.chars.data();
	char* const last = first + text.chars.size();

	std::to_chars_result result;
	if constexpr (std::is_floating_point_v<T>) {
		if (precision > 0)
			result = std::to_chars(first, last, value, std::chars_format::general, std::min(precision, std::numeric_limits<T>::max_digits10));
		else
			result = std::to_chars(first, last, value);
	} else {
		result = std::to_chars(first, last, static_cast<text_integer_t<T>>(value));
	}

	assert(result.ec == std::errc{});
	text.size = static_cast<std::size_t>(result.ptr - first);
	return text;
}

/// libstdc++ without uselocale() (MinGW) parses long double through double: from_chars drops the extra digits
/// and rejects anything beyond the range of double
constexpr inline bool from_chars_long_double_via_double =
#if defined(__GLIBCXX__) && !defined(_GLIBCXX_HAVE_USELOCALE)
		std::numeric_limits<long double>::digits > std::numeric_limits<double>::digits;
#else
		false;
#endif

/// from_text of long double where from_chars cannot do it: from_chars still checks the syntax, strtold (exact there)
/// takes the value. The '.' becomes the decimal point of the C locale, a concurrent setlocale() is a data race
[[nodiscard]] inline std::errc long_double_from_text(std::string_view text, long double& value) {
	double syntax;
	const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), syntax);
	if (ec == std::errc::invalid_argument || end != text.data() + text.size())
		return std::errc::invalid_argument; // Out of range for double is fine, long double reaches further

	std::string localized(text);
	if (const auto dot = localized.find('.'); dot != std::string::npos)
		localized.replace(dot, 1, std::localeconv()->decimal_point);

	errno = 0;
	const long double number = std::strtold(localized.c_str(), nullptr);
	if (errno == ERANGE && (number == 0 || std::isinf(number))) // A subnormal is in range
		return std::errc::result_out_of_range;

	value = number;
	return {};
}

/// Parses the whole text as T: no surrounding whitespace, no leading '+'. On failure value is left unchanged and
/// the result is std::errc::invalid_argument or std::errc::result_out_of_range
template <class T>
		requires std::is_arithmetic_v<T> && (!std::same_as<T, bool>)
[[nodiscard]] std::errc from_text(std::string_view text, T& value) {
	const char* const last = text.data() + text.size();

	// Workaround to handle long double precision parsing issue with from_chars
	if constexpr (std::is_same_v<T, long double> && from_chars_long_double_via_double)
		return long_double_from_text(text, value);

	std::from_chars_result result;
	if constexpr (std::is_floating_point_v<T>) {
		T number;
		result = std::from_chars(text.data(), last, number);
		if (result.ec == std::errc{} && result.ptr == last)
			value = number;
	} else {
		text_integer_t<T> number;
		result = std::from_chars(text.data(), last, number);
		if (result.ec == std::errc{} && result.ptr == last)
			value = static_cast<T>(number);
	}

	if (result.ec == std::errc{} && result.ptr != last)
		return std::errc::invalid_argument; // "12abc"
	return result.ec;
}

/// The text quoted for a message, cut short: input text can be any length
[[nodiscard]] inline std::string quoted_excerpt(std::string_view text) {
	static constexpr std::size_t max_excerpt_length = 40;
	if (text.size() <= max_excerpt_length)
		return "'" + std::string(text) + "'";
	return "'" + std::string(text.substr(0, max_excerpt_length)) + "...'";
}

} // namespace vide::detail ------------------------------------------------------------------------
