#pragma once

#include <vide/details/reserve.hpp>
#include <vide/details/throw.hpp>

#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Shared implementation of the std-like set serializers, ordered and unordered
template <class Archive, class Set>
inline void implementation_set_save(Archive& ar, const Set& set) {
	ar.size_tag(set.size());

	for (const auto& i : set)
		ar(i);
}

/// unique_keys: a duplicate key throws instead of vanishing in the container; false for the multi containers
template <bool unique_keys, class Archive, class Set>
inline void implementation_set_load(Archive& ar, Set& set) {
	const auto size = ar.size_tag();

	set.clear();

	// Only a reserve spends of the reserve budget
	if constexpr (util::reservable<Set>)
		util::reserve(set, ar.template claim_reserve_budget<typename Set::value_type>(size));

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename Set::key_type key;

		ar(key);
		// Hint at the end is mandatory to preserve the insertion order for multiset
		set.emplace_hint(set.end(), std::move(key));
	}

	if constexpr (unique_keys)
		if (set.size() != size)
			detail::throw_duplicate_keys(size - set.size());
}

} // namespace vide --------------------------------------------------------------------------------
