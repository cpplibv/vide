#pragma once

#include <vide/archive/fwd.hpp>
#include <vide/binary_data.hpp>
#include <vide/binary_serializable_type.hpp>
#include <vide/details/binary_stream.hpp>
#include <vide/macros.hpp>
#include <vide/size_tag.hpp>
#include <vide/vide.hpp>

#include <cstddef>
#include <istream>
#include <memory>
#include <ostream>


namespace vide { // --------------------------------------------------------------------------------

/// Saves values as their raw in-memory bytes, with no names and no header: the fastest and most compact format.
/// Loads only where byte order and type sizes match the saving machine; PortableBinaryOutputArchive handles
/// the byte order. Open file streams with std::ios::binary
class BinaryOutputArchive : public OutputArchive<BinaryOutputArchive, BinaryArchive> {
	detail::BinaryWriter writer;

public:
	explicit BinaryOutputArchive(std::ostream& stream) :
		writer(stream) {}

	/// Starts over on stream as if newly constructed on it, reusing the allocated memory
	void reset(std::ostream& stream) {
		resetState();
		writer = detail::BinaryWriter(stream);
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
		writer.write(std::addressof(value), sizeof(T));
	}

	template <class As, std::size_t ElementSize>
	VIDE_FORCE_INLINE void process_as(As&, const BinaryData<ElementSize>& tag) {
		writer.write(tag.data, tag.size * ElementSize);
	}
};

// -------------------------------------------------------------------------------------------------

/// Loads the data of BinaryOutputArchive. Reads from the current position of a seekable stream; the bytes up to
/// its end bound the memory reserved for containers (VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER)
class BinaryInputArchive : public InputArchive<BinaryInputArchive, BinaryArchive> {
	detail::BinaryReader reader;

public:
	explicit BinaryInputArchive(std::istream& stream) :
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
		reader.read(std::addressof(value), sizeof(T));
	}

	template <class As, std::size_t ElementSize>
	VIDE_FORCE_INLINE void process_as(As&, BinaryData<ElementSize>& tag) {
		reader.read(tag.data, tag.size * ElementSize);
	}
};

} // namespace vide --------------------------------------------------------------------------------

// Polymorphic support
VIDE_REGISTER_ARCHIVE(vide::BinaryOutputArchive)
VIDE_REGISTER_ARCHIVE(vide::BinaryInputArchive)
