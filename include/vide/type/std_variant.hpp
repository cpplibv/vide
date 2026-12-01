#pragma once

#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <string>
#include <variant>


namespace vide { // --------------------------------------------------------------------------------

namespace detail {

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_variant_index_out_of_range(std::size_t index, std::size_t alternatives) {
	throw Exception("Invalid 'index' " + std::to_string(index) + " when deserializing std::variant of " + std::to_string(alternatives) + " alternatives.");
}

} // namespace detail

template <>
struct serializer<std::monostate> {
	template <class Archive>
	static void serialize(Archive&, std::monostate&, std::uint32_t) {}
};

template <typename... Types>
struct serializer<std::variant<Types...>> {
	static_assert(sizeof...(Types) < 256, "Variant serialization only supported up to 255 type.");

	template <class Archive>
	static void serialize(Archive& ar, std::variant<Types...>& variant, std::uint32_t) {
		if constexpr (Archive::is_output) {
			const auto index = static_cast<std::uint8_t>(variant.index());
			ar.nvp("type", index);
			std::visit([&](const auto& value) {
				ar.nvp("value", value);
			}, variant);

		} else { // Archive::is_input ---
			std::uint8_t index;
			ar.nvp("type", index);
			if (index >= sizeof...(Types))
				detail::throw_variant_index_out_of_range(index, sizeof...(Types));

			template for (constexpr std::size_t I : std::views::indices(sizeof...(Types))) {
				if (I == index) {
					variant.template emplace<I>();
					ar.nvp("value", std::get<I>(variant));
					return;
				}
			}
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
