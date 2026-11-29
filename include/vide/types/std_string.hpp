#pragma once

#include <vide/details/throw.hpp>
#include <vide/details/utf8.hpp>
#include <vide/serializer.hpp>

#include <concepts>
#include <cstdint>
#include <string>
#include <string_view>


namespace vide::detail { // -----------------------------------------------------------------------

/// Throws unless text is valid UTF-8.
inline void verify_u8string(std::u8string_view text) {
	if (const auto valid = valid_utf8_length(reinterpret_cast<const char*>(text.data())); valid != text.size())
		throw_invalid_utf8("std::u8string is not valid UTF-8.", valid);
}

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

template <class CharT, class Traits, class Alloc>
struct serializer<std::basic_string<CharT, Traits, Alloc>> {
	template <class Archive>
	static void serialize(Archive& ar, std::basic_string<CharT, Traits, Alloc>& str, std::uint32_t) {
		if constexpr (Archive::is_output) {
			if constexpr (std::same_as<CharT, char8_t>)
				detail::verify_u8string(str);

			ar.size_tag(str.size());
			if constexpr (Archive::template supports_binary<CharT>)
				ar.binary_data(str.data(), str.size());
			else
				for (const CharT& element : str)
					ar(element);

		} else { // Archive::is_input ---
			const auto size = ar.size_tag();

			if constexpr (Archive::template supports_binary<CharT>) {
				ar.template validate_read_size<CharT>(size);
				str.resize(size);
				ar.binary_data(str.data(), str.size());

			} else {
				const auto reservable = ar.template claim_reserve_budget<CharT>(size);
				if (reservable == size) {
					str.resize(reservable);
					for (CharT& element : str)
						ar(element);

				} else {
					str.clear();
					str.reserve(reservable);
					for (typename Archive::size_type i = 0; i < size; ++i) {
						CharT element{};
						ar(element);
						str.push_back(element);
					}
				}
			}

			if constexpr (std::same_as<CharT, char8_t>)
				detail::verify_u8string(str);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
