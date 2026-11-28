#pragma once

#include <stdexcept>


namespace vide {

// -------------------------------------------------------------------------------------------------

/// An exception class thrown when things go wrong at runtime
/// @ingroup Utility
struct Exception : public std::runtime_error {
	using std::runtime_error::runtime_error;
};

// -------------------------------------------------------------------------------------------------

} // namespace vide
