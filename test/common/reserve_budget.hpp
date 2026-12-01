#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <tuple>

#include "roundtrip.hpp"
#include "sample_structs.hpp"
#include "serialization_calls.hpp"


// Input archives reserve container memory from a budget proportional to the input size
// (VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER); elements past it are loaded one by one

constexpr std::size_t bulky_padding_size = 4096;

/// Far beyond any test input; fits a 32 bit VIDE_SIZE_TYPE too
constexpr std::size_t forged_size = std::numeric_limits<std::uint32_t>::max();

/// Two ints in every archive, kilobytes in memory: a container of them always outgrows the reserve budget
struct StructBulky : StructBase {
	std::array<std::byte, bulky_padding_size> padding{};

	using StructBase::StructBase;

	template <typename Archive>
	void serialize(Archive& ar) {
		record_call<Archive>(this);
		ar(x)(y);
	}
};

/// Spends all of the reserve budget left in the input archive it loads from; containers after it load element by
/// element. Saves nothing
struct ReserveBudgetSpender {
	template <typename Archive>
	void serialize(Archive& ar) {
		if constexpr (Archive::is_input)
			std::ignore = ar.template claim_reserve_budget<std::byte>(std::numeric_limits<typename Archive::size_type>::max());
	}

	constexpr bool operator==(const ReserveBudgetSpender&) const = default;
};

namespace detail {

template <typename Element>
struct ForgedSize {
	std::size_t claimed_size;
	Element element;

	template <typename Archive>
	void save(Archive& ar) const {
		auto size = static_cast<typename Archive::size_type>(claimed_size);
		ar.size_tag(size);
		ar(element);
	}
};

} // namespace detail

/// Archive content of a container whose size tag claims claimed_size elements, followed by a single element.
/// Only binary sizes can lie: text archives take the size from the data itself
template <typename Ar, typename Element>
[[nodiscard]] std::string forged_size_data(std::size_t claimed_size, const Element& element) {
	return save<Ar>(detail::ForgedSize<Element>{claimed_size, element});
}
