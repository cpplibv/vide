#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_map.hpp>

#include <cstdint>
#include <unordered_map>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class T, class H, class KE, class A>
struct serializer<std::unordered_map<K, T, H, KE, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::unordered_map<K, T, H, KE, A>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map, map.key_eq(), map.hash_function());
		else
			::vide::implementation_map_load<true>(ar, map, map.key_eq(), map.hash_function());
	}
};

template <class K, class T, class H, class KE, class A>
struct serializer<std::unordered_multimap<K, T, H, KE, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::unordered_multimap<K, T, H, KE, A>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map, map.key_eq(), map.hash_function());
		else
			::vide::implementation_map_load<false>(ar, map, map.key_eq(), map.hash_function());
	}
};

} // namespace vide --------------------------------------------------------------------------------
