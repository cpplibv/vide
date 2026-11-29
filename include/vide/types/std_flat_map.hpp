#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/types/implementation_map.hpp>

#include <cstdint>
#include <flat_map>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class T, class C, class KC, class MC>
struct serializer<std::flat_map<K, T, C, KC, MC>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::flat_map<K, T, C, KC, MC>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map);
		else
			::vide::implementation_map_load<true>(ar, map);
	}
};

template <class K, class T, class C, class KC, class MC>
struct serializer<std::flat_multimap<K, T, C, KC, MC>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::flat_multimap<K, T, C, KC, MC>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map);
		else
			::vide::implementation_map_load<false>(ar, map);
	}
};

} // namespace vide --------------------------------------------------------------------------------
