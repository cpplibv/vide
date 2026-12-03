#pragma once

#include <vide/concept.hpp>
#include <vide/details/reserve.hpp>
#include <vide/details/throw.hpp>

#include <type_traits>
#include <utility>


namespace vide { // --------------------------------------------------------------------------------

/// Shared implementation of the std-like set serializers, ordered and unordered
/// keyFunctions: the comparator, or the key equality and hash; those with a validate(key) member check every key
template <class Archive, class Set, class... KeyFunctions>
inline void implementation_set_save(Archive& ar, const Set& set, const KeyFunctions&... keyFunctions) {
	ar.size_tag(set.size());

	for (const auto& i : set) {
		if constexpr (Archive::enforce_validation)
			template for (const auto& function : {keyFunctions...})
				if constexpr (key_validator<std::remove_cvref_t<decltype(function)>, typename Set::key_type>)
					function.validate(i);
		ar(i);
	}
}

/// unique_keys: a duplicate key throws instead of vanishing in the container; false for the multi containers
template <bool unique_keys, class Archive, class Set, class... KeyFunctions>
inline void implementation_set_load(Archive& ar, Set& set, const KeyFunctions&... keyFunctions) {
	const auto size = ar.size_tag();

	set.clear();

	// Only a reserve spends of the reserve budget
	if constexpr (util::reservable<Set>)
		util::reserve(set, ar.template claim_reserve_budget<typename Set::value_type>(size));

	for (typename Archive::size_type i = 0; i < size; ++i) {
		typename Set::key_type key;

		ar(key);
		if constexpr (Archive::enforce_validation)
			template for (const auto& function : {keyFunctions...})
				if constexpr (key_validator<std::remove_cvref_t<decltype(function)>, typename Set::key_type>)
					function.validate(key);
		// Hint at the end is mandatory to preserve the insertion order for multiset
		set.emplace_hint(set.end(), std::move(key));
	}

	if constexpr (unique_keys)
		if (set.size() != size)
			detail::throw_duplicate_keys(size - set.size());
}

} // namespace vide --------------------------------------------------------------------------------
