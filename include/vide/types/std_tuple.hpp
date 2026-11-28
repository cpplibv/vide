#pragma once

#include <vide/serializer.hpp>

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <meta>
#include <ranges>
#include <string>
#include <tuple>


namespace vide { // --------------------------------------------------------------------------------
namespace detail {

consteval std::string tuple_element_name_of(std::size_t index) {
	char digits[std::numeric_limits<std::size_t>::digits10 + 1];
	const auto end = std::to_chars(std::begin(digits), std::end(digits), index).ptr;
	return "tuple_element" + std::string(digits, end);
}

/// Name of element I in text archives: "tuple_element3". Stored in the data, so it stays fixed
/// (and cached across different types)
template <std::size_t I>
inline constexpr const char* tuple_element_name = std::define_static_string(tuple_element_name_of(I));

} // namespace detail

// -------------------------------------------------------------------------------------------------

template <class... Types>
struct serializer<std::tuple<Types...>> {
	template <class Archive>
	static void serialize(Archive& ar, std::tuple<Types...>& tuple, std::uint32_t) {
		template for (constexpr std::size_t I : std::views::indices(sizeof...(Types)))
			ar.nvp(detail::tuple_element_name<I>, std::get<I>(tuple));
	}
};

} // namespace vide --------------------------------------------------------------------------------
