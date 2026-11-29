#pragma once

#include <vide/serializer.hpp>
#include <vide/types/std_string.hpp>

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Stored as its generic format std::u8string: "dir/file.txt" on every platform. A path that is not valid UTF-8
/// throws, on save and on load
template <>
struct serializer<std::filesystem::path> {
	static constexpr bool minimal = true;

	// u8string on purpose: the narrow encoding of generic_string() is up to the platform
	template <class Archive>
	static void serialize(Archive& ar, std::filesystem::path& path, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar(path.generic_u8string());

		} else { // Archive::is_input ---
			std::u8string generic;
			ar(generic);
			path = std::filesystem::path(std::move(generic), std::filesystem::path::generic_format);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
