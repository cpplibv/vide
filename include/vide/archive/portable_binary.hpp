#pragma once

#include <vide/archive/fwd.hpp>
#include <vide/binary_data.hpp>
#include <vide/binary_serializable_type.hpp>
#include <vide/details/binary_stream.hpp>
#include <vide/macros.hpp>
#include <vide/size_tag.hpp>
#include <vide/vide.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <istream>
#include <limits>
#include <memory>
#include <ostream>
#include <type_traits>


// Data layout: the values as in binary archives, each arithmetic value big endian (network byte order).
// Type sizes stay the business of the user: long is 4 bytes on Windows and 8 on Linux, fixed width types
// are portable

static_assert(std::endian::native == std::endian::little || std::endian::native == std::endian::big,
		"Portable binary requires a little or a big endian platform");

// binary_data() only knows the element size, not whether it is floating point
static_assert(std::numeric_limits<float>::is_iec559 && std::numeric_limits<double>::is_iec559,
		"Portable binary only supports IEEE 754 standardized floating point");

namespace vide::detail { // -----------------------------------------------------------------------

/// True when native values differ from their portable binary form
constexpr inline bool portable_binary_swaps_bytes = std::endian::native == std::endian::little;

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

/// Binary archive that loads on machines of either byte order: values are saved big endian, swapped on little
/// endian machines. Same type sizes are still required on both ends. Open file streams with std::ios::binary
class PortableBinaryOutputArchive : public OutputArchive<PortableBinaryOutputArchive, BinaryArchive> {
	/// Bytes of the stack buffer that swapped elements pass through: one write per chunk, not per element
	static constexpr std::size_t swap_buffer_size = 4096;

	detail::BinaryWriter writer;

public:
	explicit PortableBinaryOutputArchive(std::ostream& stream) :
		writer(stream) {}

	/// Starts over on stream as if newly constructed on it, reusing the allocated memory
	void reset(std::ostream& stream) {
		resetState();
		writer = detail::BinaryWriter(stream);
	}

private:
	template <std::size_t ElementSize>
	void write(const void* data, std::size_t count) {
		if constexpr (ElementSize == 1 || !detail::portable_binary_swaps_bytes) {
			writer.write(data, count * ElementSize);
		} else {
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
	}

public:
	using OutputArchive::process_as;

	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As& as, const SizeTag<Size>& tag) {
		as.process_as(as, tag.size);
	}

	template <class As>
	VIDE_FORCE_INLINE void process_as(As&, const bool value) {
		writer.writeBool(value);
	}

	template <class As, binary_serializable_type T>
	VIDE_FORCE_INLINE void process_as(As&, const T& value) {
		detail::check_portable_value<T>();
		write<sizeof(T)>(std::addressof(value), 1);
	}

	template <class As, std::size_t ElementSize>
	VIDE_FORCE_INLINE void process_as(As&, const BinaryData<ElementSize>& tag) {
		write<ElementSize>(tag.data, tag.size);
	}
};

// -------------------------------------------------------------------------------------------------

/// Loads the data of PortableBinaryOutputArchive into native byte order. Reads from the current position of a
/// seekable stream, like BinaryInputArchive
class PortableBinaryInputArchive : public InputArchive<PortableBinaryInputArchive, BinaryArchive> {
	detail::BinaryReader reader;

public:
	explicit PortableBinaryInputArchive(std::istream& stream) :
		reader(stream) {
		reserveMemoryBudget = reader.remaining() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER;
	}

	/// Starts over on stream as if newly constructed on it, reusing the allocated memory: loads from its current
	/// position. Throws on an unseekable stream, which leaves the archive as it was
	void reset(std::istream& stream) {
		detail::BinaryReader next(stream);
		resetState();
		reader = next;
		reserveMemoryBudget = reader.remaining() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER;
	}

	/// Bytes left unread in the input, see validate_read_size()
	[[nodiscard]] std::size_t unread_bytes() const {
		return reader.remaining();
	}

private:
	template <std::size_t ElementSize>
	void read(void* data, std::size_t count) {
		reader.read(data, count * ElementSize);
		if constexpr (ElementSize > 1 && detail::portable_binary_swaps_bytes)
			detail::swap_element_bytes<ElementSize>(static_cast<std::byte*>(data), count);
	}

public:
	using InputArchive::process_as;

	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As& as, SizeTag<Size>& tag) {
		as.process_as(as, tag.size);
	}

	template <class As>
	VIDE_FORCE_INLINE void process_as(As&, bool& value) {
		value = reader.readBool();
	}

	template <class As, binary_serializable_type T>
	VIDE_FORCE_INLINE void process_as(As&, T& value) {
		detail::check_portable_value<T>();
		read<sizeof(T)>(std::addressof(value), 1);
	}

	template <class As, std::size_t ElementSize>
	VIDE_FORCE_INLINE void process_as(As&, BinaryData<ElementSize>& tag) {
		read<ElementSize>(tag.data, tag.size);
	}
};

} // namespace vide --------------------------------------------------------------------------------

// Polymorphic support
VIDE_REGISTER_ARCHIVE(vide::PortableBinaryOutputArchive)
VIDE_REGISTER_ARCHIVE(vide::PortableBinaryInputArchive)
