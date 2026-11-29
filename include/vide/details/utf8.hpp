#pragma once

#include <cstddef>
#include <string_view>


namespace vide::detail { // ------------------------------------------------------------------------

/// Length of the longest well-formed UTF-8 prefix of text: text.size() when all of it is valid, otherwise the
/// offset of the first ill-formed sequence. "a\xC3\xA9\xFF" -> 3
[[nodiscard]] constexpr std::size_t valid_utf8_length(std::string_view text) {
	std::size_t offset = 0;
	while (offset < text.size()) {
		const unsigned lead = static_cast<unsigned char>(text[offset]);
		if (lead < 0x80) {
			++offset;
			continue;
		}

		// 80..BF only continue a sequence; C0 and C1 could only start overlong forms, F5..FF code points past U+10FFFF
		const std::size_t length = lead < 0xC2 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : lead < 0xF5 ? 4 : 0;
		if (length == 0 || text.size() - offset < length)
			return offset;

		// Narrower than 80..BF after four leads (table 3-7 of the Unicode standard): E0 A0..BF and F0 90..BF rule
		// out overlong forms, ED 80..9F the surrogates, F4 80..8F code points past U+10FFFF
		const unsigned second = static_cast<unsigned char>(text[offset + 1]);
		const unsigned second_min = lead == 0xE0 ? 0xA0 : lead == 0xF0 ? 0x90 : 0x80;
		const unsigned second_max = lead == 0xED ? 0x9F : lead == 0xF4 ? 0x8F : 0xBF;
		if (second < second_min || second > second_max)
			return offset;

		for (std::size_t i = 2; i < length; ++i)
			if ((static_cast<unsigned char>(text[offset + i]) & 0xC0u) != 0x80u)
				return offset;

		offset += length;
	}
	return offset;
}

} // namespace vide::detail ------------------------------------------------------------------------
