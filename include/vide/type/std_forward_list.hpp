#pragma once

#include <vide/serializer.hpp>

#include <cstddef>
#include <cstdint>
#include <forward_list>
#include <iterator>


namespace vide { // --------------------------------------------------------------------------------

template <class T, class A>
struct serializer<std::forward_list<T, A>> {
	template <class Archive>
	static void serialize(Archive& ar, std::forward_list<T, A>& forward_list, std::uint32_t) {
		if constexpr (Archive::is_output) {
			// An extra pass for the size: forward_list does not know its own
			ar.size_tag(static_cast<std::size_t>(std::distance(forward_list.begin(), forward_list.end())));
			for (const auto& i : forward_list)
				ar(i);

		} else { // Archive::is_input ---
			const auto size = ar.size_tag();
			const auto reservable = ar.template claim_reserve_budget<T>(size);

			if (reservable == size) {
				forward_list.resize(reservable);
				for (auto& i : forward_list)
					ar(i);
			} else {
				forward_list.clear();
				auto last = forward_list.before_begin();
				for (typename Archive::size_type i = 0; i < size; ++i) {
					last = forward_list.emplace_after(last);
					ar(*last);
				}
			}
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
