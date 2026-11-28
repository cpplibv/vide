#pragma once

#include <vide/access.hpp>
#include <vide/concept.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <meta>
#include <string_view>
#include <vector>


namespace vide { // --------------------------------------------------------------------------------

/// Opts a class into reflection based serialization: struct [[=vide::reflect]] Settings { ... };
/// Annotations are not inherited, so a derived class opts in on its own
struct reflect_t {};
inline constexpr reflect_t reflect;

namespace detail {

template <std::size_t N>
consteval std::array<int, N> make_index_array() {
	std::array<int, N> indices;
	for (std::size_t i = 0; i < N; ++i)
		indices[i] = static_cast<int>(i);
	return indices;
}

template <class T>
consteval bool has_reflect_annotation() {
	if (!std::meta::is_class_type(^^T))
		return false;
	return std::ranges::any_of(annotations_of(^^T), [](std::meta::info annotation) {
		return remove_const(type_of(annotation)) == ^^reflect_t;
	});
}

/// Annotations of member that can validate it. Tested against the member type: a validator constrained to
/// ranges is no validator for an int, and [[=3]] is none for anything
consteval std::vector<std::meta::info> validators_of(std::meta::info member) {
	const auto member_ref = add_lvalue_reference(type_of(member));
	std::vector<std::meta::info> validators;
	for (const auto annotation : annotations_of(member))
		if (is_invocable_type(add_lvalue_reference(type_of(annotation)), {member_ref}))
			validators.push_back(annotation);
	return validators;
}

/// ar.base_class() reaches the base through a static_cast from outside the class, so access applies
template <class T, class Base>
consteval std::string_view non_public_base_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot reflect the non-public base [" + diagnostic_name<Base>() + "] of [" + diagnostic_name<T>() + "].\n"
			"    Make the base public, or drop [[=vide::reflect]] and give the class a serializer of its own.\n");
}

} // namespace detail

// -------------------------------------------------------------------------------------------------

/// Serializes the public bases of T as ar.base_class() / ar.virtual_base_class() would, then every
/// non-static data member named after its identifier, with its validator annotations
template <class T>
	requires (detail::has_reflect_annotation<T>())
struct serializer<T> : copy_class_version_of<T> {
	template <class Archive>
	static void serialize(Archive& ar, T& var, std::uint32_t) {
		static constexpr auto bases = define_static_array(bases_of(^^T, std::meta::access_context::unchecked()));
		template for (constexpr std::meta::info base : bases) {
			using Base = [:type_of(base):];
			if constexpr (!is_public(base)) {
				static_assert(false, detail::non_public_base_message<T, Base>());
			} else if constexpr (Empty<Base> && !serializable_with<Archive, Base>) {
				// An empty mixin without a serializer; there is nothing to store
			} else if constexpr (is_virtual(base)) {
				ar.template virtual_base_class<Base>(&var);
			} else {
				ar.template base_class<Base>(&var);
			}
		}

		static constexpr auto members = define_static_array(nonstatic_data_members_of(^^T, std::meta::access_context::unchecked()));
		template for (constexpr std::meta::info member : members) {
			static constexpr auto validators = define_static_array(detail::validators_of(member));

			// An index pack on purpose: the validators array itself cannot be spliced as a pack
			[[maybe_unused]] // GCC 16.2 false positive: unused pack with splice
			static constexpr auto [...validatorsIndices] = detail::make_index_array<validators.size()>();
			ar.nvp(identifier_of(member).data(), var.[:member:], [:constant_of(validators[validatorsIndices]):]...);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
