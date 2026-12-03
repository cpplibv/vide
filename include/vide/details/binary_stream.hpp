#pragma once

#include <vide/exception.hpp>
#include <vide/macros.hpp>

#include <cstddef>
#include <cstdint>
#include <ios>
#include <istream>
#include <ostream>
#include <string>


namespace vide::detail { // -----------------------------------------------------------------------

// Raw byte access of the binary archives. Straight through the stream buffer on purpose: no sentry per value,
// and the state and formatting flags of the stream are bypassed. Open file streams with std::ios::binary

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_short_write(std::size_t requested, std::streamsize written) {
	throw Exception("Failed to write " + std::to_string(requested) + " bytes to output stream. Wrote " + std::to_string(written));
}

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_short_read(std::size_t requested, std::streamsize read) {
	throw Exception("Failed to read " + std::to_string(requested) + " bytes from input stream. Read " + std::to_string(read));
}

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_invalid_bool(std::uint8_t byte, std::streamoff position) {
	throw Exception("Invalid bool value '" + std::to_string(byte) + "' at byte " + std::to_string(position));
}

// -------------------------------------------------------------------------------------------------

class BinaryWriter {
	std::ostream* stream;

public:
	explicit BinaryWriter(std::ostream& stream) :
		stream(&stream) {}

	/// Throws unless all size bytes are written
	void write(const void* data, std::size_t size) {
		const auto written = stream->rdbuf()->sputn(static_cast<const char*>(data), static_cast<std::streamsize>(size));
		if (static_cast<std::size_t>(written) != size)
			throw_short_write(size, written);
	}

	void writeBool(bool value) {
		const std::uint8_t byte = value;
		write(&byte, sizeof(byte));
	}
};

// -------------------------------------------------------------------------------------------------

/// Reads from the current position of the stream up to its end, which is measured once, at construction.
/// The stream has to be seekable: a pipe or socket stream throws
class BinaryReader {
	std::istream* stream;
	std::istream::pos_type end;

public:
	explicit BinaryReader(std::istream& stream) :
		stream(&stream) {
		const auto begin = stream.tellg();
		stream.seekg(0, std::ios::end);
		end = stream.tellg();
		if (begin == -1 || end == -1 || !stream.seekg(begin))
			throw Exception("Failed to seek stream to determine binary size.");
	}

	/// Throws unless all size bytes are read
	void read(void* data, std::size_t size) {
		const auto readSize = stream->rdbuf()->sgetn(static_cast<char*>(data), static_cast<std::streamsize>(size));
		if (static_cast<std::size_t>(readSize) != size)
			throw_short_read(size, readSize);
	}

	/// Throws on a byte other than 0 or 1: any other bit pattern in a bool is undefined behavior
	[[nodiscard]] bool readBool() {
		std::uint8_t byte;
		read(&byte, sizeof(byte));
		if (byte > 1)
			throw_invalid_bool(byte, static_cast<std::streamoff>(stream->tellg()) - 1);
		return byte == 1;
	}

	/// Bytes left unread
	[[nodiscard]] std::size_t remaining() const {
		return static_cast<std::size_t>(end - stream->tellg());
	}
};

} // namespace vide::detail ------------------------------------------------------------------------
