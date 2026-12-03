# vide

Header-only C++26 serialization library, forked from [cereal](https://github.com/USCiLab/cereal) and **not compatible**
with it. User docs and the change log are in `README.md`. The data format is stable since v4.0.0: a change to
serialized output is a breaking change.

## Layout

- `include/vide/` - the library
  - `vide.hpp` - core: `InputArchive` / `OutputArchive`, dispatch to `vide::serializer<T>`
  - `serializer.hpp` - `vide::serializer<T>`, the only serialization entry point; no free functions, no ADL
  - `base_class.hpp`, `binary_data.hpp`, `deferred_data.hpp`, `map_item.hpp`, `size_tag.hpp` - tag types the archive
    API creates (`ar.size_tag(n)` -> `SizeTag`), so proxies and archives can intercept them
  - `archive/` - the archives; `details/binary_stream.hpp` and `details/text_value.hpp` hold what the binary and the
    text ones share
  - `type/` - serializers of std, boost, smart pointer, polymorphic, sealed and reflected types
  - `details/` - internals
  - `macros.hpp` - user configuration
  - `external/` - bundled RapidJSON and RapidXML; third-party, leave it alone
- `test/` - doctest tests, one executable per `.cpp`; `common/` holds the shared test code
- `sandbox/` - examples and experiments, built by default
- `doc/` - Doxygen setup; `DoxygenLayout.xml` is the stock `doxygen -l` layout with a custom navigation bar
- `cicd/` - `coverage.sh` and `docs.sh`, run by CI and locally

## Build and test

GCC 16+, CMake 3.24+, Ninja, LLD. Build types: `DEBUG`, `RELEASE`, `DEV` (`-O3` without static linking, the usual one).

```sh
cmake -S . -B build/dev -G Ninja -DCMAKE_BUILD_TYPE=DEV -DCMAKE_LINKER_TYPE=LLD
ninja -C build/dev -j 12
ctest --test-dir build/dev -j 12 --output-on-failure
```

- A compile takes up to 1 GB of RAM: size `-j` by memory
- Every public and `test/common/` header compiles standalone, so each includes what it uses
- Warning free under the strict warning set of `CMakeLists.txt`; Doxygen warnings are errors too
- Windows (MinGW) and Linux: `int64_t` is `long` on one, `long long` on the other. Never overload on fixed width
  typedefs, dispatch on `sizeof` and signedness
- Docs: `cicd/docs.sh`
- Coverage: `cicd/coverage.sh [build-dir]`, needs gcovr. On a slow mount use a local build-dir
  (`cicd/coverage.sh /tmp/vide-coverage`) and keep it between runs. A coverage build left in the checkout is read
  too; delete an interrupted one

## Tests

- A `.cpp` in `test/<area>/` is picked up by glob: `core/pod.cpp` -> `test_core_pod`
- One `TEST_CASE_TEMPLATE` per feature over an archive list of `common/archives.hpp`, `SUBCASE`s for its aspects:
  ```cpp
  TEST_CASE_TEMPLATE("std::vector", Ar, VIDE_ALL_ARCHIVES) {
  	auto gen = test_rng();
  	check_roundtrip<Ar>(random_container<std::vector<int>>(gen, 100));
  }
  ```
- `check_roundtrip<Ar>(value)` is the default assertion: equal values, and every instrumented object ran its own
  save and load exactly once. Equal values alone can come from the wrong function or a skipped load
- Instrument test types: serialization functions start with `record_call<Archive>(this)`; pass them as
  `check_roundtrip<Ar, MyType>`
- Load into a value initialized object, so give values that differ from it
- Randomness only through `test_rng()`, seeded by `--rand-seed`
- Coverage stays near 100%: test every added line and branch, error paths included. Left uncovered: other
  platforms only (big endian, 32 bit `unsigned long`), failing streams or allocations, unreachable fallbacks
- Compile-fail tests: a `.cpp` in `test/compile_fail/` with `// Expected: <regex>` lines, one error per file.
  `// Expected raw:` matches the output with its ANSI colors
- vide's own compile errors: a `detail::*_message<T>()` built with `details/diagnostic.hpp`, asserted by
  `static_assert(false, message)` in an `if constexpr` branch of its own, so no follow-up errors

## Code style

For new and touched code; older parts don't follow it yet.

- Modern, portable C++26; `constexpr` when able
- No `inline` where it is implied
- Fields at the top of the class
- 1TBS, no braces around single statement bodies
- Tabs; continuation lines get two extra tabs, constructor initializer lists one

```cpp
class Window {
	int width;
	int height;

public:
	constexpr Window(int width, int height) :
		width(width),
		height(height) {}

	constexpr bool contains(int x, int y) const {
		if (x < 0 || y < 0)
			return false;

		return x < width &&
				y < height;
	}
};
```

## Conventions

- `.idea/` and the CLion `build/*` folders are the maintainer's IDE state: don't edit, revert or commit them
- Commit messages: one imperative subject line, no body, no trailing period ("Add boost flat_set and flat_map
  serializers"); renames name old and new
- README change log: one short line per user-visible change, for library users
- `KNOWN_ISSUES.md` and `todo.txt` track open problems and plans
