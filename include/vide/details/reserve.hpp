#pragma once

#include <concepts>
#include <cstddef>
#include <utility>


namespace vide::util { // -------------------------------------------------------------------------

/// Has a reserve() of its own: std::vector, std::unordered_map, boost flat containers
template <class C>
concept has_reserve = requires (C& container, std::size_t size) { container.reserve(size); };

/// std::flat_set or std::flat_multiset over a key container with reserve()
template <class C>
concept reservable_flat_set = has_reserve<typename C::container_type> &&
		requires (C& container, typename C::container_type& keys) {
			{ std::move(container).extract() } -> std::same_as<typename C::container_type>;
			container.replace(std::move(keys));
		};

/// std::flat_map or std::flat_multimap over a key and a mapped container, both with reserve()
template <class C>
concept reservable_flat_map = has_reserve<typename C::key_container_type> && has_reserve<typename C::mapped_container_type> &&
		requires (C& container, typename C::containers& containers) {
			{ std::move(container).extract() } -> std::same_as<typename C::containers>;
			container.replace(std::move(containers.keys), std::move(containers.values));
		};

/// Can make room for more elements up front: through its own reserve(), or that of the containers a
/// flat adaptor wraps. Node based containers cannot: std::map, std::set, std::list
template <class C>
concept reservable = has_reserve<C> || reservable_flat_set<C> || reservable_flat_map<C>;

/// Reserves room for size elements, keeping the elements held. A flat adaptor is left empty when the
/// reserve of its containers throws
template <reservable C>
constexpr void reserve(C& container, std::size_t size) {
	if constexpr (has_reserve<C>) {
		container.reserve(size);

	} else if constexpr (reservable_flat_set<C>) {
		// Taken out sorted and put back unchanged: the sorted precondition of replace() holds
		auto keys = std::move(container).extract();
		keys.reserve(size);
		container.replace(std::move(keys));

	} else {
		auto containers = std::move(container).extract();
		containers.keys.reserve(size);
		containers.values.reserve(size);
		container.replace(std::move(containers.keys), std::move(containers.values));
	}
}

} // namespace vide::util ------------------------------------------------------------------------
