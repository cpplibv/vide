#pragma once

#include <vide/details/throw.hpp>
#include <vide/serializer.hpp>

#include <cstddef>
#include <cstdint>
#include <inplace_vector>


namespace vide { // --------------------------------------------------------------------------------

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
				detail::throw_exception("Invalid std::inplace_vector data: more elements than its capacity");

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
