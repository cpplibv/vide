#pragma once

#include <vide/types/std_deque.hpp> // The default container of stack

#include <cstdint>
#include <stack>


namespace vide { // --------------------------------------------------------------------------------
namespace stack_detail {

/// The protected container of stack, reached through a derived class
template <class T, class C>
inline const C& container(const std::stack<T, C>& stack) {
	struct H : public std::stack<T, C> {
		static const C& get(const std::stack<T, C>& s) {
			return s.*(&H::c);
		}
	};

	return H::get(stack);
}

} // namespace stack_detail ------------------------------------------------------------------------

/// Stored as its underlying container
template <class T, class C>
struct serializer<std::stack<T, C>> {
	static constexpr bool minimal = true;

	template <class Archive>
	static void serialize(Archive& ar, std::stack<T, C>& stack, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar(stack_detail::container(stack));

		} else { // Archive::is_input ---
			C container;
			ar(container);
			stack = std::stack<T, C>(std::move(container));
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
