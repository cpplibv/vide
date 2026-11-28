#pragma once

#include <vide/details/throw.hpp>
#include <vide/serializer.hpp>

#include <cstddef>
#include <cstdint>
#include <ranges>
#include <variant>


namespace vide { // --------------------------------------------------------------------------------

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

		} else { // --- Archive::is_input ---
			std::uint8_t index;
			ar.nvp("type", index);
			if (index >= sizeof...(Types))
				detail::throw_exception("Invalid 'index' when deserializing std::variant");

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
