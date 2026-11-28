//

#pragma once

#include <vide/details/throw.hpp>
#include <vide/details/traits.hpp>


namespace vide { // --------------------------------------------------------------------------------

//! @internal
template <class Archive, class SetT>
inline void implementation_set_save(Archive& ar, const SetT& set) {
	ar.size_tag(set.size());

	for (const auto& i : set)
		ar(i);
}

//! @internal
template <class Archive, class SetT>
inline void implementation_set_load(Archive& ar, SetT& set) {
	const auto size = ar.size_tag();

	set.clear();

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename SetT::key_type key;

		ar(key);
		// Hint at the end is mandatory to preserve the insertion order for multiset
		set.emplace_hint(set.end(), std::move(key));
	}

	// A multi container keeps every element
	if constexpr (traits::unique_keys<SetT>)
		if (set.size() != size)
			detail::throw_duplicate_keys(size - set.size());
}

} // namespace vide --------------------------------------------------------------------------------
