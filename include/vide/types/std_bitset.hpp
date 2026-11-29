/// @file
/// std::bitset serializer
/// @ingroup STLSupport

#pragma once

#include <vide/details/throw.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/types/enum.hpp>
#include <vide/types/std_string.hpp>

#include <algorithm>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>


namespace vide { // --------------------------------------------------------------------------------

namespace bitset_detail {

/// Stored encoding of a bitset; the values are part of the data
enum class [[=vide::enumerators]] type : std::uint8_t {
	ulong = 0,
	ullong = 1,
	string = 2,
	bits = 3,
};

constexpr inline std::size_t ulong_bits = std::numeric_limits<unsigned long>::digits;
constexpr inline std::size_t ullong_bits = std::numeric_limits<unsigned long long>::digits;

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_bit_past_size(std::size_t size) {
	throw Exception("Invalid bitset data: a set bit past the " + std::to_string(size) + " bits of the bitset.");
}

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_string_length_mismatch(std::size_t length, std::size_t size) {
	throw Exception("Invalid bitset data string of " + std::to_string(length) + " characters for a bitset of " + std::to_string(size) + " bits.");
}

/// bitset<N> from a stored ulong or ullong. Throws for a bit past N: the value is not one a bitset<N> saved
template <std::size_t N>
[[nodiscard]] std::bitset<N> from_integer(unsigned long long value) {
	if constexpr (N < ullong_bits)
		if (value >> N != 0)
			throw_bit_past_size(N);
	return std::bitset<N>(value);
}

} // namespace bitset_detail -----------------------------------------------------------------------

template <std::size_t N>
struct serializer<std::bitset<N>> {
	template <class Archive>
	static void serialize(Archive& ar, std::bitset<N>& bits, std::uint32_t) {
		if constexpr (Archive::is_output) {
			if constexpr (Archive::is_binary_archive) {
				ar.nvp("type", bitset_detail::type::bits);

				// 8 bits per chunk, bits[0] is 0x80 of the first one
				std::uint8_t chunk = 0;
				std::uint8_t mask = 0x80;
				for (std::size_t i = 0; i < N; ++i) {
					if (bits[i])
						chunk |= mask;

					mask = static_cast<std::uint8_t>(mask >> 1);
					if (mask == 0) {
						ar(chunk);
						chunk = 0;
						mask = 0x80;
					}
				}

				// A partial last chunk
				if (mask != 0x80)
					ar(chunk);

			} else if ((bits >> bitset_detail::ulong_bits).none()) {
				// Text archives: the narrowest representation that holds the bits. The width of unsigned long is
				// the platform's; loading accepts either, both are read as unsigned long long
				ar.nvp("type", bitset_detail::type::ulong);
				ar.nvp("data", bits.to_ulong());
			} else if ((bits >> bitset_detail::ullong_bits).none()) {
				ar.nvp("type", bitset_detail::type::ullong);
				ar.nvp("data", bits.to_ullong());
			} else {
				ar.nvp("type", bitset_detail::type::string);
				ar.nvp("data", bits.to_string());
			}

		} else { // Archive::is_input ---
			bitset_detail::type type;
			ar.nvp("type", type);

			// No default: the enum domain rejects any other type
			switch (type) {
			case bitset_detail::type::ulong: [[fallthrough]];
			case bitset_detail::type::ullong: {
				unsigned long long value;
				ar.nvp("data", value);
				bits = bitset_detail::from_integer<N>(value);
				break;
			}

			case bitset_detail::type::string: {
				std::string text;
				ar.nvp("data", text);
				if (text.size() != N)
					bitset_detail::throw_string_length_mismatch(text.size(), N);
				if (!std::ranges::all_of(text, [](char c) { return c == '0' || c == '1'; }))
					detail::throw_exception("Invalid bitset data string");
				bits = std::bitset<N>(text);
				break;
			}

			case bitset_detail::type::bits: {
				// Picked by the stored type at runtime, not by the archive at compile time: keeps old data loadable
				std::uint8_t chunk = 0;
				std::uint8_t mask = 0;

				bits.reset();
				for (std::size_t i = 0; i < N; ++i) {
					if (mask == 0) {
						ar(chunk);
						mask = 0x80;
					}

					if (chunk & mask)
						bits[i] = true;

					mask = static_cast<std::uint8_t>(mask >> 1);
				}
				break;
			}
			}
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
