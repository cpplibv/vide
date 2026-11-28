//

#include <vide/archives/binary.hpp>
#include <vide/archives/portable_binary.hpp>
#include <vide/types/std_map.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/for_each_type.hpp"
#include "common/random.hpp"
#include "common/roundtrip.hpp"
#include "common/sample_structs.hpp"


namespace { // -------------------------------------------------------------------------------------

template <typename T>
[[nodiscard]] T byte_swapped(T value) {
	auto bytes = std::bit_cast<std::array<std::byte, sizeof(T)>>(value);
	std::ranges::reverse(bytes);
	return std::bit_cast<T>(bytes);
}

/// Bit pattern, so swapped floating point values compare reliably (a swapped float can be NaN)
template <typename T>
[[nodiscard]] auto bits(T value) {
	if constexpr (sizeof(T) == 1)
		return std::bit_cast<std::uint8_t>(value);
	else if constexpr (sizeof(T) == 2)
		return std::bit_cast<std::uint16_t>(value);
	else if constexpr (sizeof(T) == 4)
		return std::bit_cast<std::uint32_t>(value);
	else
		return std::bit_cast<std::uint64_t>(value);
}

[[nodiscard]] std::string bytes(std::initializer_list<int> values) {
	std::string result;
	for (const int value : values)
		result.push_back(static_cast<char>(value));
	return result;
}

/// Value as it is stored: big endian
template <typename T>
[[nodiscard]] T to_big_endian(T value) {
	return std::endian::native == std::endian::big ? value : byte_swapped(value);
}

struct CArrayOwner {
	std::int32_t values[2][3]{};

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("values", values);
	}

	bool operator==(const CArrayOwner&) const = default;
};

} // namespace -------------------------------------------------------------------------------------

TEST_CASE("portable binary layout") {
	CHECK_EQ(save<PortableBinaryArchives>(std::uint32_t{0x01020304}), bytes({0x01, 0x02, 0x03, 0x04}));
	CHECK_EQ(save<PortableBinaryArchives>(std::int16_t{-2}), bytes({0xFF, 0xFE}));
	CHECK_EQ(save<PortableBinaryArchives>(true), bytes({1}));
	CHECK_EQ(save<PortableBinaryArchives>(1.0), bytes({0x3F, 0xF0, 0, 0, 0, 0, 0, 0}));

	SUBCASE("C arrays keep their element order, each element swapped on its own") {
		const std::uint16_t values[3] = {0x0102, 0x0304, 0x0506};
		CHECK_EQ(save<PortableBinaryArchives>(values), bytes({0x01, 0x02, 0x03, 0x04, 0x05, 0x06}));
	}

	SUBCASE("binary_data swaps each element, also past one buffer of swapped bytes") {
		std::vector<std::uint32_t> elements(3000); // 12000 bytes: three chunks of the 4096 byte swap buffer
		for (std::size_t i = 0; i < elements.size(); ++i)
			elements[i] = static_cast<std::uint32_t>(i);

		std::ostringstream os;
		{
			vide::PortableBinaryOutputArchive ar(os);
			ar.binary_data(elements.data(), elements.size());
		}
		const std::string data = std::move(os).str();

		REQUIRE_EQ(data.size(), elements.size() * sizeof(std::uint32_t));
		for (std::size_t i = 0; i < elements.size(); ++i) {
			std::uint32_t stored;
			std::memcpy(&stored, data.data() + i * sizeof(std::uint32_t), sizeof(stored));
			CHECK_EQ(stored, to_big_endian(elements[i]));
		}
	}
}

TEST_CASE("portable binary round trip") {
	using Ar = PortableBinaryArchives;
	auto gen = test_rng();

	SUBCASE("arithmetic values") {
		for_each_type<bool, char, std::uint8_t, std::int8_t, std::uint16_t, std::int16_t, std::uint32_t, std::int32_t,
				std::uint64_t, std::int64_t, float, double>([&]<typename T> {
			for (int i = 0; i < 100; ++i)
				check_roundtrip<Ar>(random_value<T>(gen));
		});
	}

	SUBCASE("contiguous containers") { // Saved through binary_data
		for_each_type<std::uint8_t, std::int16_t, std::uint32_t, std::int64_t, float, double>([&]<typename T> {
			check_roundtrip<Ar>(random_container<std::vector<T>>(gen, 100));
			check_roundtrip<Ar>(random_container<std::vector<T>>(gen, 5000));
		});
	}

	SUBCASE("C arrays") {
		CArrayOwner owner;
		for (auto& row : owner.values)
			for (auto& value : row)
				value = random_value<std::int32_t>(gen);
		check_roundtrip<Ar>(owner);
	}

	SUBCASE("structs and maps") {
		for_each_sample_struct([&]<typename S> {
			check_roundtrip<Ar>(random_value<S>(gen));
			check_roundtrip<Ar>(random_container<std::vector<S>>(gen, 50));
		});
		check_roundtrip<Ar>(random_container<std::map<std::string, std::int64_t>>(gen, 50));
	}
}

TEST_CASE("portable binary loads hand made big endian data") {
	auto gen = test_rng();

	for_each_type<bool, std::uint8_t, std::int8_t, std::uint16_t, std::int16_t, std::uint32_t, std::int32_t,
			std::uint64_t, std::int64_t, float, double>([&]<typename T> {
		for (int i = 0; i < 100; ++i) {
			const T value = random_value<T>(gen);
			const std::string data = save<BinaryArchives>(to_big_endian(value));
			CHECK_EQ(bits(load<PortableBinaryArchives, T>(data)), bits(value));
		}
	});
}
