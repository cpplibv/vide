#pragma once

#include <vide/concept.hpp>
#include <vide/details/reserve.hpp>
#include <vide/details/throw.hpp>
#include <vide/map_item.hpp>

#include <type_traits>
#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Shared implementation of the std-like pair associative container serializers
/// keyFunctions: the comparator, or the key equality and hash; those with a validate(key) member check every key
template <typename Archive, typename Map, typename... KeyFunctions>
inline void implementation_map_save(Archive& ar, const Map& map, const KeyFunctions&... keyFunctions) {
	ar.size_tag(map.size());

	for (const auto& i : map) {
		if constexpr (Archive::enforce_validation)
			template for (const auto& function : {keyFunctions...})
				if constexpr (key_validator<std::remove_cvref_t<decltype(function)>, typename Map::key_type>)
					function.validate(i.first);
		ar(MapItem{i.first, i.second});
	}
}

/// unique_keys: a duplicate key throws instead of vanishing in the container; false for the multi containers
template <bool unique_keys, typename Archive, typename Map, typename... KeyFunctions>
inline void implementation_map_load(Archive& ar, Map& map, const KeyFunctions&... keyFunctions) {
	const auto size = ar.size_tag();

	map.clear();

	// Only a reserve spends of the reserve budget
	if constexpr (util::reservable<Map>)
		util::reserve(map, ar.template claim_reserve_budget<typename Map::value_type>(size));

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename Map::key_type key;
		typename Map::mapped_type value;

		ar(MapItem{key, value});
		if constexpr (Archive::enforce_validation)
			template for (const auto& function : {keyFunctions...})
				if constexpr (key_validator<std::remove_cvref_t<decltype(function)>, typename Map::key_type>)
					function.validate(key);
		// Hint at the end is mandatory to preserve the insertion order for multiset
		map.emplace_hint(map.end(), std::move(key), std::move(value));
	}

	if constexpr (unique_keys)
		if (map.size() != size)
			detail::throw_duplicate_keys(size - map.size());
}

} // namespace vide --------------------------------------------------------------------------------
