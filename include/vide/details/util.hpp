#pragma once

#include <cstddef>
#include <cstdlib>
#include <functional>
#include <memory>
#include <meta>
#include <string>
#include <string_view>
#include <typeinfo>

#ifndef _MSC_VER
	#include <cxxabi.h>
#endif


namespace vide::util { // -------------------------------------------------------------------------

/// Mixes the hash of value into seed. Order matters: plain ^ maps (a, b) and (b, a), or any
/// (a, a), to the same hash
template <class T>
[[nodiscard]] inline std::size_t hash_combine(std::size_t seed, const T& value) noexcept {
	// Fractional bits of the golden ratio: spreads the bits of a small or zero hash
	constexpr auto golden_ratio_bits = static_cast<std::size_t>(0x9e3779b97f4a7c15ull);
	return seed ^ (std::hash<T>{}(value) + golden_ratio_bits + (seed << 6) + (seed >> 2));
}

/// Readable name of T for messages, without default template arguments: "std::vector<int>"
// A template on purpose, the argument drops aliases: display_string_of(^^T) on a member alias T reads
// "vide::serializer<std::shared_ptr<X>>::T {aka X}", and ^^std::int64_t (a using-declaration) does not compile
template <class T>
constexpr inline std::string_view type_name = std::meta::display_string_of(^^T);

/// Name behind a type_info, for types only known at runtime (the dynamic type of an object). Spelled
/// the platform's way, "std::vector<int, std::allocator<int> >" (Itanium ABI) or
/// "class std::vector<int,class std::allocator<int> >" (MSVC); type_name<T> reads better when T is known
[[nodiscard]] inline std::string demangle(const char* mangledName) {
#ifdef _MSC_VER
	// type_info::name() of the MSVC ABI is readable already; clang-cl included
	return std::string(mangledName);
#else
	int status = 0;
	const std::unique_ptr<char, decltype(&std::free)> demangled{abi::__cxa_demangle(mangledName, nullptr, nullptr, &status), &std::free};
	return status == 0 ? std::string(demangled.get()) : std::string(mangledName);
#endif
}

/// A type known at compile time, carried at runtime: info to compare, name for messages.
/// Compares by type_info, a shared library may hold its own copy of object_type<T>
struct ObjectType {
	const std::type_info* info;
	std::string_view name;

	[[nodiscard]] bool operator==(const ObjectType& other) const noexcept {
		return *info == *other.info;
	}
};

template <class T>
constexpr inline ObjectType object_type{&typeid(T), type_name<T>};

} // namespace vide::util ------------------------------------------------------------------------
