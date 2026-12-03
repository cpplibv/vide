#pragma once

#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/type/implementation_set.hpp>

#include <boost/container/flat_set.hpp>

#include <cstdint>


namespace vide { // --------------------------------------------------------------------------------

template <class K, class C, class A>
struct serializer<boost::container::flat_set<K, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, boost::container::flat_set<K, C, A>& set, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_set_save(ar, set, set.key_comp());
		else
			::vide::implementation_set_load<true>(ar, set, set.key_comp());
	}
};

template <class K, class C, class A>
struct serializer<boost::container::flat_multiset<K, C, A>> {
	template <class Archive>
	VIDE_FORCE_INLINE static void serialize(Archive& ar, boost::container::flat_multiset<K, C, A>& multiset, std::uint32_t) {
		if constexpr (Archive::is_output)
			::vide::implementation_set_save(ar, multiset, multiset.key_comp());
		else
			::vide::implementation_set_load<false>(ar, multiset, multiset.key_comp());
	}
};

} // namespace vide --------------------------------------------------------------------------------
