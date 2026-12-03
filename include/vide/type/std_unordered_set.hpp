#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_set.hpp>

#include <cstdint>
#include <unordered_set>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class H, class KE, class A>
struct serializer<std::unordered_set<K, H, KE, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::unordered_set<K, H, KE, A>& unordered_set, std::uint32_t) {
		if constexpr (Archive::is_output) {
			::vide::implementation_set_save(ar, unordered_set, unordered_set.key_eq(), unordered_set.hash_function());

		} else { // Archive::is_input ---
			::vide::implementation_set_load<true>(ar, unordered_set, unordered_set.key_eq(), unordered_set.hash_function());
		}
	}
};

template <class K, class H, class KE, class A>
struct serializer<std::unordered_multiset<K, H, KE, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, std::unordered_multiset<K, H, KE, A>& unordered_multiset, std::uint32_t) {
		if constexpr (Archive::is_output) {
			::vide::implementation_set_save(ar, unordered_multiset, unordered_multiset.key_eq(), unordered_multiset.hash_function());

		} else { // Archive::is_input ---
			::vide::implementation_set_load<false>(ar, unordered_multiset, unordered_multiset.key_eq(), unordered_multiset.hash_function());
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
