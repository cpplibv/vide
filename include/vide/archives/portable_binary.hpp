#pragma once

#include <vide/binary_data.hpp>
#include <vide/binary_serializable_type.hpp>
#include <vide/details/binary_stream.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/size_tag.hpp>
#include <vide/vide.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <limits>
#include <memory>
#include <ostream>
#include <string>
#include <type_traits>


// Data layout: one byte order marker (0 big, 1 little endian), then the values as in binary archives, each
// arithmetic value in the byte order of the marker. Type sizes stay the business of the user: long is 4 bytes
// on Windows and 8 on Linux, fixed width types are portable

static_assert(std::endian::native == std::endian::little || std::endian::native == std::endian::big,
		"Portable binary requires a little or a big endian platform");

// binary_data() only knows the element size, not whether it is floating point
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559,
		"Portable binary only supports IEEE 754 standardized floating point");

namespace vide::detail { // -----------------------------------------------------------------------

/// Reverses the bytes of each of the count elements of ElementSize bytes starting at data
template <std::size_t ElementSize>
constexpr void swap_element_bytes(std::byte* data, std::size_t count) {
	for (std::size_t i = 0; i < count; ++i, data += ElementSize)
		std::ranges::reverse(data, data + ElementSize);
}

template <class T>
consteval void check_portable_value() {
	static_assert(!std::is_floating_point_v<T> || std::numeric_limits<T>::is_iec559,
			"Portable binary only supports IEEE 754 standardized floating point");
}

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

/// Binary archive that loads on machines of either byte order: saves in byteOrder, native by default, and
/// records it in a leading marker byte; the input archive swaps on a mismatch. Same type sizes are still
/// required on both ends. Open file streams with std::ios::binary
class PortableBinaryOutputArchive : public OutputArchive<PortableBinaryOutputArchive, BinaryArchive> {
	/// Bytes of the stack buffer that swapped elements pass through: one write per chunk, not per element
	static constexpr std::size_t swap_buffer_size = 4096;

	detail::BinaryWriter writer;
	bool swapBytes;

public:
	explicit PortableBinaryOutputArchive(std::ostream& stream, std::endian byteOrder = std::endian::native) :
		writer(stream),
		// Anything but little is big, so the marker and the swapping agree on any byteOrder value
		swapBytes((byteOrder == std::endian::little) != (std::endian::native == std::endian::little)) {
		writer.writeBool(byteOrder == std::endian::little);
	}

private:
	template <std::size_t ElementSize>
	void write(const void* data, std::size_t count) {
		if (ElementSize == 1 || !swapBytes)
			return writer.write(data, count * ElementSize);

		constexpr std::size_t elements_per_chunk = swap_buffer_size / ElementSize;
		std::array<std::byte, elements_per_chunk * ElementSize> buffer;
		const auto* source = static_cast<const std::byte*>(data);
		while (count > 0) {
			const auto chunk = std::min(count, elements_per_chunk);
			std::memcpy(buffer.data(), source, chunk * ElementSize);
			detail::swap_element_bytes<ElementSize>(buffer.data(), chunk);
			writer.write(buffer.data(), chunk * ElementSize);
			source += chunk * ElementSize;
			count -= chunk;
		}
	}

public:
	using OutputArchive::process_as;

	template <class As, class Size>
	inline void process_as(As& as, const SizeTag<Size>& tag) {
		as.process_as(as, tag.size);
	}

	template <class As>
	inline void process_as(As&, const bool value) {
		writer.writeBool(value);
	}

	template <class As, binary_serializable_type T>
	inline void process_as(As&, const T& value) {
		detail::check_portable_value<T>();
		write<sizeof(T)>(std::addressof(value), 1);
	}

	template <class As, std::size_t ElementSize>
	inline void process_as(As&, const BinaryData<ElementSize>& tag) {
		write<ElementSize>(tag.data, tag.size);
	}
};

// -------------------------------------------------------------------------------------------------

/// Loads the data of PortableBinaryOutputArchive into native byte order, whichever order it was saved in.
/// Reads from the current position of a seekable stream, like BinaryInputArchive
class PortableBinaryInputArchive : public InputArchive<PortableBinaryInputArchive, BinaryArchive> {
	detail::BinaryReader reader;
	bool swapBytes = false;

public:
	explicit PortableBinaryInputArchive(std::istream& stream) :
		reader(stream) {
		reserveMemoryBudget = reader.remaining() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER;
		swapBytes = readByteOrder() != std::endian::native;
	}

	/// Bytes left unread in the input, see validate_read_size()
	[[nodiscard]] inline std::size_t maximumBinaryReadSize() const {
		return reader.remaining();
	}

private:
	std::endian readByteOrder() {
		std::uint8_t marker;
		reader.read(&marker, sizeof(marker));
		if (marker > 1)
			throw Exception("Invalid portable binary byte order marker '" + std::to_string(marker) +
					"', expected 0 (big endian) or 1 (little endian).");
		return marker == 1 ? std::endian::little : std::endian::big;
	}

	template <std::size_t ElementSize>
	void read(void* data, std::size_t count) {
		reader.read(data, count * ElementSize);
		if constexpr (ElementSize > 1)
			if (swapBytes)
				detail::swap_element_bytes<ElementSize>(static_cast<std::byte*>(data), count);
	}

public:
	using InputArchive::process_as;

	template <class As, class Size>
	inline void process_as(As& as, SizeTag<Size>& tag) {
		as.process_as(as, tag.size);
	}

	template <class As>
	inline void process_as(As&, bool& value) {
		value = reader.readBool();
	}

	template <class As, binary_serializable_type T>
	inline void process_as(As&, T& value) {
		detail::check_portable_value<T>();
		read<sizeof(T)>(std::addressof(value), 1);
	}

	template <class As, std::size_t ElementSize>
	inline void process_as(As&, BinaryData<ElementSize>& tag) {
		read<ElementSize>(tag.data, tag.size);
	}
};

} // namespace vide --------------------------------------------------------------------------------

// Polymorphic support
VIDE_REGISTER_ARCHIVE(vide::PortableBinaryOutputArchive)
VIDE_REGISTER_ARCHIVE(vide::PortableBinaryInputArchive)
