#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/util.hpp>
#include <vide/enum.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>


namespace vide { // --------------------------------------------------------------------------------

namespace detail {

/// Value outside the domain of the enum typeName. Integer is a widened_integer: two instances serve every enum
// Template and VIDE_NOINLINE only to improve compile time
template <class Integer>
[[noreturn]] VIDE_NOINLINE void throw_enum_out_of_domain(std::string_view typeName, Integer value) {
	throw Exception("Invalid '" + std::string(typeName) + "' enum value '" + std::to_string(value) + "'. The value is outside the enum domain.");
}

/// lhs < rhs across signedness; std::cmp_less refuses char and bool, both valid underlying types
template <class Lhs, class Rhs>
constexpr bool integer_less(Lhs lhs, Rhs rhs) {
	return std::cmp_less(widened_value(lhs), widened_value(rhs));
}

consteval bool is_instance_of(std::meta::info type, std::meta::info primary) {
	return has_template_arguments(type) && template_of(type) == primary;
}

/// Spelling of a domain for diagnostics, "vide::end_value(N)"; empty for types that are no domain, like [[=3]]
consteval std::string_view domain_spelling(std::meta::info type) {
	type = remove_cv(type);
	if (type == ^^unbounded_t)
		return "vide::unbounded";
	if (type == ^^enumerators_t)
		return "vide::enumerators";
	if (is_instance_of(type, ^^end_bound))
		return "vide::end_value(N)";
	if (is_instance_of(type, ^^max_bound))
		return "vide::max_value(N)";
	if (is_instance_of(type, ^^valid_if_t))
		return "vide::valid_if(predicate)";
	return {};
}

/// Bare end_value or max_value, the bound comes from the enumerator they annotate
consteval bool is_domain_marker(std::meta::info type) {
	type = remove_cv(type);
	return type == ^^end_value_t || type == ^^max_value_t;
}

struct enum_domain_resolution {
	/// Reflected constant of the specified domain; null without one, or with several
	std::meta::info domain;
	int source_count = 0;
	bool has_enumerators = false;
	/// Every domain found, as written: "[[=vide::enumerators]], count [[=vide::end_value]]"
	std::string_view sources;
	/// Domains in the wrong place: "[[=vide::end_value]] on the enum, [[=vide::unbounded]] on red"
	std::string_view misplaced;
};

template <class E>
consteval enum_domain_resolution resolve_enum_domain() {
	enum_domain_resolution resolution;
	std::string sources;
	std::string misplaced;

	const auto append = [](std::string& list, std::string_view item) {
		if (!list.empty())
			list += ", ";
		list += item;
	};

	const auto add = [&](std::meta::info domain, std::string_view source) {
		resolution.domain = ++resolution.source_count == 1 ? domain : std::meta::info{};
		append(sources, source);
	};

	if constexpr (!std::same_as<std::remove_cv_t<decltype(enum_domain_of<E>)>, unspecialized_enum_domain_t>)
		add(std::meta::reflect_constant(enum_domain_of<E>), "vide::enum_domain_of<" + std::string(display_string_of(^^E)) + ">");

	for (const auto annotation : annotations_of(^^E)) {
		const auto type = type_of(annotation);
		if (!domain_spelling(type).empty())
			add(constant_of(annotation), "[[=" + std::string(domain_spelling(type)) + "]]");
		else if (is_domain_marker(type))
			append(misplaced, remove_cv(type) == ^^end_value_t ? "[[=vide::end_value]] on the enum" : "[[=vide::max_value]] on the enum");
	}

	const auto enumerator_list = enumerators_of(^^E);
	resolution.has_enumerators = !enumerator_list.empty();
	for (const auto enumerator : enumerator_list) {
		for (const auto annotation : annotations_of(enumerator)) {
			const auto type = type_of(annotation);
			const auto name = std::string(identifier_of(enumerator));
			if (remove_cv(type) == ^^end_value_t)
				add(std::meta::reflect_constant(end_value(extract<E>(enumerator))), name + " [[=vide::end_value]]");
			else if (remove_cv(type) == ^^max_value_t)
				add(std::meta::reflect_constant(max_value(extract<E>(enumerator))), name + " [[=vide::max_value]]");
			else if (!domain_spelling(type).empty())
				append(misplaced, "[[=" + std::string(domain_spelling(type)) + "]] on " + name);
		}
	}

	resolution.sources = std::define_static_string(sources);
	resolution.misplaced = std::define_static_string(misplaced);
	return resolution;
}

/// resolve_enum_domain<E>(), evaluated once per enum
template <class E>
constexpr inline enum_domain_resolution enum_domain_resolution_of = resolve_enum_domain<E>();

/// The specified domain, else the default (vide/macros.hpp); null under VIDE_STRICT_ENUM_DOMAIN
template <class E>
consteval std::meta::info effective_enum_domain() {
	const auto resolution = enum_domain_resolution_of<E>;
	if (resolution.source_count != 0)
		return resolution.domain;
	if (VIDE_STRICT_ENUM_DOMAIN)
		return {};
	if (VIDE_RELAXED_ENUM_DOMAIN || !resolution.has_enumerators)
		return std::meta::reflect_constant(unbounded);
	return std::meta::reflect_constant(enumerators);
}

/// Null unless the domain is well-formed: exactly one, or a default; nothing misplaced
template <class E>
consteval std::meta::info valid_enum_domain() {
	// A branch of its own: naming enum_domain_resolution_of instantiates it, which an opaque enum cannot survive
	if constexpr (!std::meta::is_enumerable_type(^^E)) {
		return {};
	} else {
		const auto resolution = enum_domain_resolution_of<E>;
		if (!resolution.misplaced.empty() || resolution.source_count > 1)
			return {};
		return effective_enum_domain<E>();
	}
}

/// Whether E has a well-formed domain of type domain_type
template <class E>
consteval bool has_enum_domain_of_type(std::meta::info domain_type) {
	const auto domain = valid_enum_domain<E>();
	return domain != std::meta::info{} && remove_cv(type_of(domain)) == domain_type;
}

/// Underlying values of the enumerators of E, sorted, without duplicates
template <class E>
consteval std::span<const std::underlying_type_t<E>> enumerator_values() {
	std::vector<std::underlying_type_t<E>> values;
	for (const auto enumerator : enumerators_of(^^E))
		values.push_back(std::to_underlying(extract<E>(enumerator)));
	std::ranges::sort(values);
	values.erase(std::ranges::unique(values).begin(), values.end());
	return std::define_static_array(values);
}

template <class E>
consteval bool has_contiguous_enumerators() {
	const auto values = enumerator_values<E>();
	// Modular distance: exact for signed and unsigned alike, no overflow on the extremes
	const auto distance = static_cast<unsigned long long>(values.back()) - static_cast<unsigned long long>(values.front());
	return distance == values.size() - 1;
}

template <class E>
constexpr bool in_enum_domain(unbounded_t, E) {
	return true;
}

template <class E>
constexpr bool in_enum_domain(enumerators_t, E value) {
	static constexpr auto values = enumerator_values<E>();
	const auto underlying = std::to_underlying(value);
	if constexpr (has_contiguous_enumerators<E>())
		return !integer_less(underlying, values.front()) && !integer_less(values.back(), underlying);
	else
		return std::ranges::binary_search(values, underlying);
}

template <class E, class Integer>
constexpr bool in_enum_domain(end_bound<Integer> bound, E value) {
	const auto underlying = std::to_underlying(value);
	return !integer_less(underlying, 0) && integer_less(underlying, bound.end);
}

template <class E, class Integer>
constexpr bool in_enum_domain(max_bound<Integer> bound, E value) {
	const auto underlying = std::to_underlying(value);
	return !integer_less(underlying, 0) && !integer_less(bound.max, underlying);
}

template <class E, class Predicate>
constexpr bool in_enum_domain(const valid_if_t<Predicate>& domain, E value) {
	return static_cast<bool>(domain.predicate(value));
}

// --- Diagnostics ---------------------------------------------------------------------------------

constexpr inline std::string_view enum_domain_options =
		"    Specify one domain, annotated on the enum or on an enumerator, or for an enum you cannot annotate\n"
		"    through a vide::enum_domain_of specialization:\n"
		"\n"
		"        enum class [[=vide::unbounded]] E                 every underlying value is valid\n"
		"        enum class [[=vide::enumerators]] E               valid: the declared enumerators\n"
		"        enum class [[=vide::end_value(N)]] E              valid: [0, N)\n"
		"        enum class [[=vide::max_value(N)]] E              valid: [0, N]\n"
		"        enum class [[=vide::valid_if(predicate)]] E       valid: the values predicate returns true for\n"
		"        enum class E { ..., count [[=vide::end_value]] }  valid: [0, count)\n"
		"        enum class E { ..., last [[=vide::max_value]] }   valid: [0, last]\n"
		"        template <> constexpr inline auto vide::enum_domain_of<E> = vide::unbounded;\n";

template <class T>
consteval std::string_view opaque_enum_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize the enum [" + diagnostic_name<T>() + "] from an opaque declaration.\n"
			"    Include its definition (with the enumerator list) before serializing it.\n");
}

/// Lists every domain found: the clash may come from a vide::enum_domain_of specialization far from the enum
template <class T>
consteval std::string_view ambiguous_enum_domain_message() {
	return diagnostic_message(
			"    ERROR: Vide found more than one domain for the enum [" + diagnostic_name<T>() + "]: " +
			std::string(enum_domain_resolution_of<T>.sources) + ".\n" +
			std::string(enum_domain_options));
}

template <class T>
consteval std::string_view misplaced_enum_domain_message() {
	return diagnostic_message(
			"    ERROR: Vide found a misplaced domain in the enum [" + diagnostic_name<T>() + "]: " +
			std::string(enum_domain_resolution_of<T>.misplaced) + ".\n"
			"    Bare vide::end_value and vide::max_value mark the enumerator holding the bound, the other domains\n"
			"    annotate the enum itself.\n");
}

template <class T>
consteval std::string_view missing_enum_domain_message() {
	return diagnostic_message(
			"    ERROR: Vide found no domain for the enum [" + diagnostic_name<T>() + "], VIDE_STRICT_ENUM_DOMAIN requires one.\n" +
			std::string(enum_domain_options));
}

template <class T>
consteval std::string_view empty_enum_domain_message() {
	return diagnostic_message(
			"    ERROR: Vide found no enumerators in the enum [" + diagnostic_name<T>() + "], its enumerators domain is empty.\n" +
			std::string(enum_domain_options));
}

} // namespace detail

// -------------------------------------------------------------------------------------------------

struct enum_domain {
	/// Well-formed unbounded domain, specified or by default
	template <typename T>
	static constexpr bool is_unbounded =
			// Opaque enums take the checked path: verify() rejects them
			std::meta::is_enumerable_type(^^T) && detail::has_enum_domain_of_type<T>(^^unbounded_t);

	template <typename T>
	static constexpr bool is_binary_serializable = is_unbounded<T>;

	template <typename T>
	static constexpr void verify(const T& var) {
		// An opaque `enum class E;` is already complete (fixed underlying type), only its enumerators are
		// missing; is_complete_type cannot tell it apart
		if constexpr (!std::meta::is_enumerable_type(^^T)) {
			static_assert(false, detail::opaque_enum_message<T>());
		} else {
			static constexpr auto resolution = detail::enum_domain_resolution_of<T>;
			if constexpr (!resolution.misplaced.empty()) {
				static_assert(false, detail::misplaced_enum_domain_message<T>());
			} else if constexpr (resolution.source_count > 1) {
				static_assert(false, detail::ambiguous_enum_domain_message<T>());
			} else if constexpr (resolution.source_count == 0 && VIDE_STRICT_ENUM_DOMAIN) {
				static_assert(false, detail::missing_enum_domain_message<T>());
			} else if constexpr (detail::has_enum_domain_of_type<T>(^^enumerators_t) && !resolution.has_enumerators) {
				static_assert(false, detail::empty_enum_domain_message<T>());
			} else {
				static constexpr auto domain = [:detail::effective_enum_domain<T>():];
				if (!detail::in_enum_domain(domain, var))
					detail::throw_enum_out_of_domain(util::type_name<T>, detail::widened_value(var));
			}
		}
	}
};

// -------------------------------------------------------------------------------------------------

template <typename T>
	requires std::is_enum_v<T>
struct serializer<T> {
	static constexpr bool minimal = true;

	template <typename Archive>
	static void serialize(Archive& ar, T& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			enum_domain::verify(var);
			ar(std::to_underlying(var));

		} else { // Archive::is_input ---
			std::underlying_type_t<T> value;
			ar(value);
			var = T{value};
			enum_domain::verify(var);
		}
	}
};

// --- Default domains -----------------------------------------------------------------------------

template <>
constexpr inline auto enum_domain_of<std::byte> = unbounded;

} // namespace vide --------------------------------------------------------------------------------
