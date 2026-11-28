#pragma once

#include <vide/exception.hpp>
#include <vide/macros.hpp>

#include <cstddef>
#include <string>
#include <string_view>


namespace vide::detail { // ------------------------------------------------------------------------

// Error paths of templates call these: one call per instantiation instead of a copy of the throw, and of
// any message building, in each. Templates solely for compile time: an unused body costs nothing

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

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_read_size_failed(std::size_t requestedBytes) {
	throw Exception("Read size validation of " + std::to_string(requestedBytes) + " bytes failed.");
}

} // namespace vide::detail ------------------------------------------------------------------------
