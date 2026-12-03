#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_set.hpp>

#include <cstdint>
#include <set>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class C, class A>
struct serializer<std::set<K, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::set<K, C, A>& set, std::uint32_t) {
		if constexpr (Archive::is_output) {
			::vide::implementation_set_save(ar, set, set.key_comp());

		} else { // Archive::is_input ---
			::vide::implementation_set_load<true>(ar, set, set.key_comp());
		}
	}
};

template <class K, class C, class A>
struct serializer<std::multiset<K, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::multiset<K, C, A>& multiset, std::uint32_t) {
		if constexpr (Archive::is_output) {
			::vide::implementation_set_save(ar, multiset, multiset.key_comp());

		} else { // Archive::is_input ---
			::vide::implementation_set_load<false>(ar, multiset, multiset.key_comp());
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
