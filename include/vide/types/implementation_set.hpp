#pragma once

#include <vide/details/throw.hpp>
#include <vide/details/traits.hpp>

#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Shared implementation of the std-like set serializers, ordered and unordered
template <class Archive, class Set>
inline void implementation_set_save(Archive& ar, const Set& set) {
	ar.size_tag(set.size());

	for (const auto& i : set)
		ar(i);
}

template <class Archive, class Set>
inline void implementation_set_load(Archive& ar, Set& set) {
	const auto size = ar.size_tag();

	set.clear();
	// Ordered sets have no reserve(); only a reserve spends of the reserve budget
	if constexpr (requires { set.reserve(size); })
		set.reserve(ar.template safe_to_reserve<typename Set::value_type>(size));

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename Set::key_type key;

		ar(key);
		// Hint at the end is mandatory to preserve the insertion order for multiset
		set.emplace_hint(set.end(), std::move(key));
	}

	// A multi container keeps every element
	if constexpr (traits::unique_keys<Set>)
		if (set.size() != size)
			detail::throw_duplicate_keys(size - set.size());
}

} // namespace vide --------------------------------------------------------------------------------
