#pragma once

#include <vide/details/reserve.hpp>
#include <vide/details/throw.hpp>
#include <vide/map_item.hpp>

#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Shared implementation of the std-like pair associative container serializers
template <typename Archive, typename Map>
inline void implementation_map_save(Archive& ar, const Map& map) {
	ar.size_tag(map.size());

	for (const auto& i : map)
		ar(MapItem{i.first, i.second});
}

/// unique_keys: a duplicate key throws instead of vanishing in the container; false for the multi containers
template <bool unique_keys, typename Archive, typename Map>
inline void implementation_map_load(Archive& ar, Map& map) {
	const auto size = ar.size_tag();

	map.clear();

	// Only a reserve spends of the reserve budget
	if constexpr (util::reservable<Map>)
		util::reserve(map, ar.template claim_reserve_budget<typename Map::value_type>(size));

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename Map::key_type key;
		typename Map::mapped_type value;

		ar(MapItem{key, value});
		// Hint at the end is mandatory to preserve the insertion order for multiset
		map.emplace_hint(map.end(), std::move(key), std::move(value));
	}

	if constexpr (unique_keys)
		if (map.size() != size)
			detail::throw_duplicate_keys(size - map.size());
}

} // namespace vide --------------------------------------------------------------------------------
