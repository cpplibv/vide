#pragma once

#include <concepts>
#include <type_traits>
#include <utility>


namespace vide::detail { // ------------------------------------------------------------------------

/// long long or unsigned long long: every integer converts to one of the two without loss
template <class Integer>
using widened_integer = std::conditional_t<std::is_signed_v<Integer>, long long, unsigned long long>;

template <class V>
concept enum_bound_value = std::integral<V> || std::is_enum_v<V>;

/// Value as a widened_integer, an enumerator as its underlying value
template <enum_bound_value V>
constexpr auto widened_value(V value) {
	if constexpr (std::is_enum_v<V>)
		return static_cast<widened_integer<std::underlying_type_t<V>>>(std::to_underlying(value));
	else
		return static_cast<widened_integer<V>>(value);
}

/// Domain [0, end)
template <class Integer>
struct end_bound {
	Integer end;
};

/// Domain [0, max]
template <class Integer>
struct max_bound {
	Integer max;
};

/// Type of the unspecialized vide::enum_domain_of
struct unspecialized_enum_domain_t {};

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

// Enum domains: the valid values of an enum, checked on save and load. Declared apart from their serializer
// (vide/type/enum.hpp), so annotating an enum costs next to nothing

/// Enum domain: every underlying value is valid. enum class [[=vide::unbounded]] Flags { ... };
/// Default of enums without a domain under VIDE_RELAXED_ENUM_DOMAIN, otherwise of those without enumerators
struct unbounded_t {};
constexpr inline unbounded_t unbounded;

/// Enum domain: the declared enumerators only. enum class [[=vide::enumerators]] Mode { read = 1, write = 4 };
/// Default of enums without a domain that have enumerators
struct enumerators_t {};
constexpr inline enumerators_t enumerators;

/// Enum domain [0, end). Bare, it marks the enumerator holding the bound:
/// enum class Color { red, green, count [[=vide::end_value]] }; called, it gives the bound: vide::end_value(3)
struct end_value_t {
	template <detail::enum_bound_value V>
	consteval auto operator()(V end) const {
		return detail::end_bound{detail::widened_value(end)};
	}
};
constexpr inline end_value_t end_value;

/// Enum domain [0, max]; marks the enumerator holding the bound or gives it, as end_value does
struct max_value_t {
	template <detail::enum_bound_value V>
	consteval auto operator()(V max) const {
		return detail::max_bound{detail::widened_value(max)};
	}
};
constexpr inline max_value_t max_value;

/// Enum domain: the values predicate returns true for
template <class Predicate>
struct valid_if_t {
	Predicate predicate;
};

/// Annotations precede the enumerators, so a predicate annotated on its enum takes auto:
/// enum class [[=vide::valid_if([](auto e) { return std::to_underlying(e) % 2 != 0; })]] Odd { ... };
template <class Predicate>
consteval valid_if_t<Predicate> valid_if(Predicate predicate) {
	return {predicate};
}

/// Domain of an enum that cannot be annotated, specialized with any of the domains above:
/// template <> constexpr inline auto vide::enum_domain_of<std::byte> = vide::unbounded;
/// Must be visible wherever the enum is serialized, like any specialization
template <class E>
constexpr inline auto enum_domain_of = detail::unspecialized_enum_domain_t{};

} // namespace vide --------------------------------------------------------------------------------
