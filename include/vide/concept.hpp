#pragma once

#include <meta>
#include <type_traits>


namespace vide {

// -------------------------------------------------------------------------------------------------

template <typename T>
concept Arithmetic = std::is_arithmetic_v<T>;

template <typename T>
concept Void = std::is_void_v<T>;

template <typename T>
concept NotVoid = not std::is_void_v<T>;

template <typename T>
concept Empty = std::meta::is_complete_type(^^T) && std::is_empty_v<T>;

template <typename T>
concept LValueReference = std::is_lvalue_reference_v<T>;

/// A key function object (comparator, key equality, hash) with a validate(key) member, throwing on a key it cannot
/// handle. The set and map serializers call it on every key they save or insert
template <typename F, typename Key>
concept key_validator = requires (const F& function, const Key& key) {
	function.validate(key);
};

} // namespace vide --------------------------------------------------------------------------------
