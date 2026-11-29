#pragma once

#include <stdexcept>


namespace vide {

// -------------------------------------------------------------------------------------------------

/// Base of every exception vide throws: malformed or forged input, failed validation, unregistered types
/// @ingroup Utility
struct Exception : public std::runtime_error {
	using std::runtime_error::runtime_error;
};

// -------------------------------------------------------------------------------------------------

} // namespace vide
