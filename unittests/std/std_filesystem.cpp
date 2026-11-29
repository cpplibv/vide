#include <vide/exception.hpp>
#include <vide/types/std_filesystem.hpp>
#include <vide/types/std_string.hpp>
#include <vide/types/std_vector.hpp>

#include <concepts>
#include <filesystem>
#include <string>
#include <tuple>
#include <vector>

#include <doctest/doctest.h>

#include "common/archives.hpp"
#include "common/check_roundtrip.hpp"
#include "common/roundtrip.hpp"


TEST_CASE_TEMPLATE("std::filesystem::path", Ar, VIDE_ALL_ARCHIVES) {
	using std::filesystem::path;

	SUBCASE("roundtrip") {
		check_roundtrip<Ar>(path{});
		check_roundtrip<Ar>(path{"file.txt"});
		check_roundtrip<Ar>(path{"dir/sub/file.tar.gz"});
		check_roundtrip<Ar>(path{"dir/sub/"});
		check_roundtrip<Ar>(path{"/usr/lib/libc.so"});
		check_roundtrip<Ar>(path{"C:/Windows/notepad.exe"});
		check_roundtrip<Ar>(path{"../.."});
		check_roundtrip<Ar>(path{u8"könyvtár/fájl.txt"});
		check_roundtrip<Ar>(std::vector<path>{"a", "b/c", "/d"});
	}

	SUBCASE("into a non-empty path") {
		check_load_over<Ar>(path{"dir/file.txt"}, path{"/other/longer/path"});
		check_load_over<Ar>(path{}, path{"/other"});
	}

	SUBCASE("stored as its generic string") {
		CHECK_EQ(save<Ar>(path{"dir"} / "file.txt"), save<Ar>(std::string("dir/file.txt")));
		CHECK_EQ(roundtrip_as<Ar, path>(std::string("dir/file.txt")), path{"dir"} / "file.txt");
	}

	SUBCASE("stored in UTF-8") {
		CHECK_EQ(save<Ar>(path{u8"dir/\u0171.txt"}), save<Ar>(std::string("dir/\xC5\xB1.txt")));
		CHECK_EQ(roundtrip_as<Ar, path>(std::string("dir/\xC5\xB1.txt")), path{u8"dir/\u0171.txt"});
	}

	SUBCASE("not valid UTF-8") {
		CHECK_THROWS_AS((std::ignore = load<Ar, path>(save<Ar>(std::string("dir/\xC0\x80")))), vide::Exception);

		// Only a narrow native path holds arbitrary bytes; a wide one fails to convert before vide sees it
		if constexpr (std::same_as<path::value_type, char>)
			CHECK_THROWS_AS((std::ignore = save<Ar>(path{"dir/\xC0\x80"})), vide::Exception);
	}
}
