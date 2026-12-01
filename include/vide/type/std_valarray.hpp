#pragma once

#include <vide/serializer.hpp>

#include <cstdint>
#include <valarray>
#include <vector>


namespace vide { // --------------------------------------------------------------------------------

template <class T>
struct serializer<std::valarray<T>> {
	template <class Archive>
	static void serialize(Archive& ar, std::valarray<T>& valarray, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.size_tag(valarray.size());

			if constexpr (Archive::template supports_binary<T>)
				ar.binary_data(std::begin(valarray), valarray.size());
			else
				for (const auto& i : valarray)
					ar(i);

		} else { // Archive::is_input ---
			const auto size = ar.size_tag();

			if constexpr (Archive::template supports_binary<T>) {
				ar.template validate_read_size<T>(size);
				valarray.resize(size);
				ar.binary_data(std::begin(valarray), valarray.size());

			} else {
				const auto reservable = ar.template claim_reserve_budget<T>(size);
				if (reservable == size) {
					valarray.resize(reservable);
					for (T& element : valarray)
						ar(element);

				} else {
					// valarray cannot grow element by element: collect into a vector first
					std::vector<T> temp;
					temp.reserve(reservable);
					for (typename Archive::size_type i = 0; i < size; ++i) {
						T& element = temp.emplace_back();
						ar(element);
					}

					// Every element loaded, so size is backed by the input now
					valarray.resize(size);
					for (typename Archive::size_type i = 0; i < size; ++i)
						valarray[i] = std::move(temp[i]);
				}
			}
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
