//

#include <vide/archives/binary.hpp>
#include <vide/archives/portable_binary.hpp>
#include <vide/types/std_vector.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <ostream>
#include <sstream>
#include <streambuf>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/roundtrip.hpp"


namespace { // -------------------------------------------------------------------------------------

/// Output that takes Capacity bytes, then refuses the rest
template <std::size_t Capacity>
class FixedBuffer : public std::streambuf {
	std::array<char, Capacity> storage{};

public:
	FixedBuffer() {
		setp(storage.data(), storage.data() + storage.size());
	}
};

/// Readable, but tellg() and seekg() fail, like on a pipe
class UnseekableBuffer : public std::streambuf {
	std::string content;

public:
	explicit UnseekableBuffer(std::string content) :
		content(std::move(content)) {
		setg(this->content.data(), this->content.data(), this->content.data() + this->content.size());
	}
};

/// Raw bytes of value, as the binary archive stores it
template <typename T>
[[nodiscard]] std::string raw(const T& value) {
	std::string result(sizeof(T), '\0');
	std::memcpy(result.data(), &value, sizeof(T));
	return result;
}

} // namespace -------------------------------------------------------------------------------------

TEST_CASE("binary layout") {
	CHECK_EQ(save<BinaryArchives>(std::int32_t{-7}), raw(std::int32_t{-7}));
	CHECK_EQ(save<BinaryArchives>(2.5), raw(2.5));
	CHECK_EQ(save<BinaryArchives>(true), std::string(1, '\1'));

	SUBCASE("containers store their size, then the elements") {
		const std::vector<std::uint16_t> elements{1, 2, 3};
		CHECK_EQ(save<BinaryArchives>(elements), raw(vide::size_type{3}) + raw(elements[0]) + raw(elements[1]) + raw(elements[2]));
	}
}

TEST_CASE_TEMPLATE("binary streams", Ar, VIDE_BINARY_ARCHIVES) {
	const std::uint32_t value = 0x01020304;
	const std::string data = save<Ar>(value);
	REQUIRE_EQ(data.size(), sizeof(value));

	SUBCASE("loading starts at the current position of the stream") {
		std::istringstream is("prefix" + data);
		is.seekg(6);
		typename Ar::input ar(is);
		CHECK_EQ(ar.unread_bytes(), sizeof(value));
		CHECK_EQ(ar.template load<std::uint32_t>(), value);
		CHECK_EQ(ar.unread_bytes(), 0);
	}

	SUBCASE("archives follow each other in one stream") {
		std::stringstream ss;
		{
			typename Ar::output first(ss);
			first(value);
		}
		{
			typename Ar::output second(ss);
			second(std::uint16_t{7});
		}
		typename Ar::input first(ss);
		CHECK_EQ(first.template load<std::uint32_t>(), value);
		typename Ar::input second(ss);
		CHECK_EQ(second.unread_bytes(), sizeof(std::uint16_t));
		CHECK_EQ(second.template load<std::uint16_t>(), 7);
	}

	SUBCASE("validate_read_size bounds the request by the unread input") {
		std::istringstream is(data);
		typename Ar::input ar(is);
		CHECK_NOTHROW(ar.template validate_read_size<std::uint32_t>(1));
		CHECK_NOTHROW(ar.template validate_read_size<std::uint8_t>(4));
		CHECK_THROWS_WITH_AS(ar.template validate_read_size<std::uint32_t>(2), "Read size validation of 8 bytes failed.", vide::Exception);
	}

	SUBCASE("truncated input throws") {
		const std::string truncated = data.substr(0, data.size() - 1);
		CHECK_THROWS_WITH_AS((std::ignore = load<Ar, std::uint32_t>(truncated)), "Failed to read 4 bytes from input stream. Read 3", vide::Exception);
	}

	SUBCASE("an unseekable input stream throws") {
		UnseekableBuffer buffer(data);
		std::istream is(&buffer);
		CHECK_THROWS_WITH_AS(typename Ar::input{is}, "Failed to seek stream to determine binary size.", vide::Exception);
	}

	SUBCASE("a full output stream throws") {
		FixedBuffer<3> buffer;
		std::ostream os(&buffer);
		typename Ar::output ar(os);
		CHECK_THROWS_WITH_AS(ar(value), "Failed to write 4 bytes to output stream. Wrote 3", vide::Exception);
	}
}
