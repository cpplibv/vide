#pragma once

// The defaults: std::deque for queue, std::vector and std::less for priority_queue
#include <vide/types/functional.hpp>
#include <vide/types/std_deque.hpp>
#include <vide/types/std_vector.hpp>

#include <cstdint>
#include <queue>


namespace vide { // --------------------------------------------------------------------------------
namespace queue_detail {

/// The protected container of queue, reached through a derived class
template <class T, class C>
inline const C& container(const std::queue<T, C>& queue) {
	struct H : public std::queue<T, C> {
		static const C& get(const std::queue<T, C>& q) {
			return q.*(&H::c);
		}
	};

	return H::get(queue);
}

/// The protected container of priority_queue
template <class T, class C, class Comp>
inline const C& container(const std::priority_queue<T, C, Comp>& priority_queue) {
	struct H : public std::priority_queue<T, C, Comp> {
		static const C& get(const std::priority_queue<T, C, Comp>& pq) {
			return pq.*(&H::c);
		}
	};

	return H::get(priority_queue);
}

/// The protected comparator of priority_queue
template <class T, class C, class Comp>
inline const Comp& comparator(const std::priority_queue<T, C, Comp>& priority_queue) {
	struct H : public std::priority_queue<T, C, Comp> {
		static const Comp& get(const std::priority_queue<T, C, Comp>& pq) {
			return pq.*(&H::comp);
		}
	};

	return H::get(priority_queue);
}

} // namespace queue_detail ------------------------------------------------------------------------

template <class T, class C>
struct serializer<std::queue<T, C>> {
	template <class Archive>
	static void serialize(Archive& ar, std::queue<T, C>& queue, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.nvp("container", queue_detail::container(queue));

		} else { // Archive::is_input ---
			C container;
			ar.nvp("container", container);
			queue = std::queue<T, C>(std::move(container));
		}
	}
};

template <class T, class C, class Comp>
struct serializer<std::priority_queue<T, C, Comp>> {
	template <class Archive>
	static void serialize(Archive& ar, std::priority_queue<T, C, Comp>& priority_queue, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.nvp("comparator", queue_detail::comparator(priority_queue));
			ar.nvp("container", queue_detail::container(priority_queue));

		} else { // Archive::is_input ---
			Comp comparator;
			ar.nvp("comparator", comparator);

			C container;
			ar.nvp("container", container);

			priority_queue = std::priority_queue<T, C, Comp>(std::move(comparator), std::move(container));
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
