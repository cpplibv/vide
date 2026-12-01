#pragma once

#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>

#include <cstddef>
#include <cstdint>
#include <inplace_vector>
#include <string>


namespace vide { // --------------------------------------------------------------------------------

namespace detail {

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_inplace_vector_overflow(std::uintmax_t size, std::size_t capacity) {
	throw Exception("Invalid std::inplace_vector data: " + std::to_string(size) + " elements exceed its capacity of " + std::to_string(capacity) + ".");
}

} // namespace detail

/// Same data as std::vector; loading more elements than the capacity throws
template <class T, std::size_t N>
struct serializer<std::inplace_vector<T, N>> {
	template <class Archive>
	static void serialize(Archive& ar, std::inplace_vector<T, N>& vector, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.size_tag(vector.size());
			if constexpr (Archive::template supports_binary<T>)
				ar.binary_data(vector.data(), vector.size());
			else
				for (const auto& v : vector)
					ar(v);

		} else { // Archive::is_input ---
			const auto size = ar.size_tag();
			if (size > N)
				detail::throw_inplace_vector_overflow(size, N);

			// No reserve budget: the storage is inline, bounded by N
			vector.resize(size);
			if constexpr (Archive::template supports_binary<T>)
				ar.binary_data(vector.data(), vector.size());
			else
				for (T& element : vector)
					ar(element);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
