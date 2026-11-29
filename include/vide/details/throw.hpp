#pragma once

#include <vide/exception.hpp>
#include <vide/macros.hpp>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>


namespace vide::detail { // ------------------------------------------------------------------------

// Error paths of templates call these: one call per instantiation instead of a copy of the throw, and of
// any message building, in each. Templates only to improve compile time: an unused body costs nothing

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_exception(const char* message) {
	throw Exception(message);
}

/// The failure of ar.verify(); message as given to it
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_validation_failed(std::string_view message) {
	throw Exception("Validation failed during serialization: " + std::string(message));
}

/// A container with unique keys kept fewer elements than loaded
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_duplicate_keys(std::size_t duplicates) {
	throw Exception("Failed to load container with unique key constraint. Found " + std::to_string(duplicates) + " duplicate key.");
}

/// Names the bytes requested, or both factors when their product does not fit std::size_t
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_read_size_failed(std::uintmax_t numElements, std::size_t elementSize) {
	const bool bytesFit = numElements <= std::numeric_limits<std::size_t>::max() / elementSize;
	const std::string requested = bytesFit ?
			std::to_string(numElements * elementSize) + " bytes" :
			std::to_string(numElements) + " elements of " + std::to_string(elementSize) + " bytes";
	throw Exception("Read size validation of " + requested + " failed.");
}

/// offset: of the first ill-formed sequence, as detail::valid_utf8_length() returns it
template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_invalid_utf8(std::string_view message, std::size_t offset) {
	throw Exception(std::string(message) + " Ill-formed sequence at byte " + std::to_string(offset) + ".");
}

} // namespace vide::detail ------------------------------------------------------------------------
