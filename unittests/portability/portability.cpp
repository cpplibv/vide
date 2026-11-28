// Saved by one build and loaded by the other, 32 and 64 bit both ways, see run_portability_test.cmake.
// Fixed width types only: long and std::size_t differ between the two

#include <vide/archives/portable_binary.hpp>
#include <vide/types/memory.hpp>
#include <vide/types/std_map.hpp>
#include <vide/types/std_vector.hpp>

#include <bit>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <string_view>
#include <vector>


namespace { // -------------------------------------------------------------------------------------

constexpr const char* data_file = "portable.vide";

constexpr std::endian foreign_order = std::endian::native == std::endian::little ? std::endian::big : std::endian::little;

struct Point {
	std::int32_t x = 0;
	std::int64_t y = 0;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("x", x);
		ar.nvp("y", y);
	}

	bool operator==(const Point&) const = default;
};

struct Payload {
	std::int32_t number = 0;
	double real = 0;
	std::vector<std::map<std::uint32_t, Point>> maps;
	std::shared_ptr<Point> shared;

	template <class Archive>
	void serialize(Archive& ar) {
		ar.nvp("number", number);
		ar.nvp("real", real);
		ar.nvp("maps", maps);
		ar.nvp("shared", shared);
	}

	bool operator==(const Payload& other) const {
		return number == other.number && real == other.real && maps == other.maps &&
				shared != nullptr && other.shared != nullptr && *shared == *other.shared;
	}
};

[[nodiscard]] Payload expected_payload() {
	Payload payload{7, 0.1, std::vector<std::map<std::uint32_t, Point>>(5), std::make_shared<Point>(33, 64)};
	for (auto& map : payload.maps)
		for (std::uint32_t i = 0; i < 32; ++i)
			map[i] = Point{static_cast<std::int32_t>(i), std::int64_t{i} << 40};
	return payload;
}

} // namespace -------------------------------------------------------------------------------------

/// Usage: portability_test <save | load | remove> <bits>
int main(int argc, char** argv) {
	if (argc != 3) {
		std::cerr << "Usage: " << argv[0] << " <save | load | remove> <bits>\n";
		return 2;
	}

	const std::string_view command = argv[1];
	std::cerr << "Portability test: " << command << ", " << argv[2] << " bit\n";

	// Two archives back to back: native byte order, then the foreign one
	if (command == "save") {
		std::ofstream os(data_file, std::ios::binary);
		vide::PortableBinaryOutputArchive{os}(expected_payload());
		vide::PortableBinaryOutputArchive{os, foreign_order}(expected_payload());
		return os ? 0 : 1;
	}

	if (command == "load") {
		std::ifstream is(data_file, std::ios::binary);
		for (const auto* order : {"native", "foreign"}) {
			if (vide::PortableBinaryInputArchive{is}.load<Payload>() != expected_payload()) {
				std::cerr << "Data saved in the " << order << " byte order loaded differently\n";
				return 1;
			}
		}
		return 0;
	}

	if (command == "remove")
		return std::remove(data_file) == 0 ? 0 : 1;

	std::cerr << "Unknown command: " << command << "\n";
	return 2;
}
