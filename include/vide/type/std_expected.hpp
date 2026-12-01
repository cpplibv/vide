#pragma once

#include <vide/serializer.hpp>

#include <cstdint>
#include <expected>
#include <type_traits>


namespace vide { // --------------------------------------------------------------------------------

template <typename T, typename E>
struct serializer<std::expected<T, E>> {
	template <class Archive>
	static void serialize(Archive& ar, std::expected<T, E>& expected, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.nvp("has_value", expected.has_value());
			if (!expected)
				ar.nvp("error", expected.error());
			else if constexpr (!std::is_void_v<T>)
				ar.nvp("value", *expected);

		} else { // Archive::is_input ---
			bool has_value;
			ar.nvp("has_value", has_value);

			// Assignment instead of emplace(): emplace() of a non-void T demands a nothrow constructor
			if (has_value) {
				expected = std::expected<T, E>{};
				if constexpr (!std::is_void_v<T>)
					ar.nvp("value", *expected);
			} else {
				expected = std::expected<T, E>{std::unexpect};
				ar.nvp("error", expected.error());
			}
		}
	}
};

/// Stored as its bare error: std::unexpected{5} -> 5. Not default constructible, so it loads only over an existing
/// object; std::vector<std::unexpected<E>> or std::optional<std::unexpected<E>> cannot load
template <typename E>
struct serializer<std::unexpected<E>> {
	static constexpr bool minimal = true;

	template <class Archive>
	static void serialize(Archive& ar, std::unexpected<E>& unexpected, std::uint32_t) {
		ar(unexpected.error());
	}
};

} // namespace vide --------------------------------------------------------------------------------
