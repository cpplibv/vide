#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_set.hpp>

#include <cstdint>
#include <flat_set>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class C, class KC>
struct serializer<std::flat_set<K, C, KC>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::flat_set<K, C, KC>& set, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_set_save(ar, set, set.key_comp());
		else
			::vide::implementation_set_load<true>(ar, set, set.key_comp());
	}
};

template <class K, class C, class KC>
struct serializer<std::flat_multiset<K, C, KC>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::flat_multiset<K, C, KC>& multiset, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_set_save(ar, multiset, multiset.key_comp());
		else
			::vide::implementation_set_load<false>(ar, multiset, multiset.key_comp());
	}
};

} // namespace vide --------------------------------------------------------------------------------
