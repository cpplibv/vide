#pragma once

#include <vide/access.hpp>

#include <concepts>
#include <utility>


namespace vide::traits { // ------------------------------------------------------------------------

template <class T>
concept is_default_constructible = requires { vide::access::construct<T>(); };

/// Container that drops an element whose key it holds already: std::map, std::set, not std::multimap
template <class C>
concept unique_keys = requires (C& container, const typename C::value_type& value) {
	{ container.insert(value) } -> std::same_as<std::pair<typename C::iterator, bool>>;
};

} // namespace vide::traits ------------------------------------------------------------------------
