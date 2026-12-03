#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_map.hpp>

#include <cstdint>
#include <boost/container/flat_map.hpp>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class T, class C, class A>
struct serializer<boost::container::flat_map<K, T, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, boost::container::flat_map<K, T, C, A>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map, map.key_comp());
		else
			::vide::implementation_map_load<true>(ar, map, map.key_comp());
	}
};

template <class K, class T, class C, class A>
struct serializer<boost::container::flat_multimap<K, T, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, boost::container::flat_multimap<K, T, C, A>& map, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_map_save(ar, map, map.key_comp());
		else
			::vide::implementation_map_load<false>(ar, map, map.key_comp());
	}
};

} // namespace vide --------------------------------------------------------------------------------
