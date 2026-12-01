#pragma once

#include <vide/serializer.hpp>

#include <compare>
#include <cstdint>
#include <functional>
#include <type_traits>


namespace vide { // --------------------------------------------------------------------------------
namespace detail {

/// Serializer of a function object without state; stores nothing
struct stateless_serializer {
	template <class Archive, class T>
	static void serialize(Archive&, T&, std::uint32_t) {}
};

} // namespace detail -------------------------------------------------------------------------------

template <class T> struct serializer<std::equal_to<T>> : detail::stateless_serializer {};
template <class T> struct serializer<std::not_equal_to<T>> : detail::stateless_serializer {};
template <class T> struct serializer<std::less<T>> : detail::stateless_serializer {};
template <class T> struct serializer<std::less_equal<T>> : detail::stateless_serializer {};
template <class T> struct serializer<std::greater<T>> : detail::stateless_serializer {};
template <class T> struct serializer<std::greater_equal<T>> : detail::stateless_serializer {};

template <> struct serializer<std::compare_three_way> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::equal_to> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::not_equal_to> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::less> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::less_equal> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::greater> : detail::stateless_serializer {};
template <> struct serializer<std::ranges::greater_equal> : detail::stateless_serializer {};

/// Only empty ones: a user std::hash<T> specialization may hold state, its own serializer covers that
template <class T>
	requires std::is_empty_v<std::hash<T>>
struct serializer<std::hash<T>> : detail::stateless_serializer {};

} // namespace vide --------------------------------------------------------------------------------
