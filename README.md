# vide

**A header-only C++26 serialization library.**

Turns C++ types into JSON, XML, binary or portable binary and back. Hardened against malicious input, no external
dependencies.

![C++26](https://img.shields.io/badge/C%2B%2B-26-blue)
![header-only](https://img.shields.io/badge/header--only-yes-brightgreen)
![version](https://img.shields.io/badge/version-4.0.0--experimental-orange)
![license](https://img.shields.io/badge/license-BSD--3--Clause-lightgrey)
[![CI](https://github.com/cpplibv/vide/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/cpplibv/vide/actions/workflows/ci.yml)
[![API reference](https://img.shields.io/badge/docs-doxygen-blue)](https://cpplibv.github.io/vide/)
[![coverage](https://img.shields.io/badge/coverage-report-blue)](https://cpplibv.github.io/vide/coverage/)

> [!WARNING]
> **v4.0.0 is experimental.** It reworks the serialization entry point and the archive internals.
> The API may still change before v4 is final, and the data of several archives and serializers
> changed (see [Release notes](#release-notes)). The latest non-experimental release is **v3.1.0**.

## Features

- **Four archive formats** - JSON, XML, binary and portable binary; RapidJSON and RapidXML are bundled
- **Standard library** - containers, smart pointers, `optional`, `variant`, `chrono` and more, plus boost flat containers
- **Untrusted input** - bounded allocations, read size checks, enum domains, smart pointer type checks
- **Validators** - `ar.nvp("items", items, ar.notempty, ar.maxsize(64))`
- **Proxy archives** - intercept or rewrite values anywhere in the serialization tree
- **Reflection** - serialize aggregates without boilerplate
- **Versioning** - per class or per archive, with helpers to skip or convert old data
- **Polymorphism** - registered types, also across shared libraries, or registry free sealed hierarchies

## Requirements

- GCC 16+ with `-freflection` (the CMake target adds the flag)
- CMake 3.24+, for the CMake integration only

## Getting started

```cpp
#include <vide/archive/json.hpp>
#include <vide/type/std_string.hpp>
#include <vide/type/std_vector.hpp>

#include <iostream>

struct Monster {
	std::string name;
	int health = 0;
	std::vector<std::string> loot;

	template <class Archive> void serialize(Archive& ar) {
		ar.nvp("name", name);
		ar.nvp("health", health);
		ar.nvp("loot", loot);
	}
};

int main() {
	Monster goblin{"Goblin", 30, {"dagger", "coin"}};

	vide::JSONOutputArchive ar(std::cout);
	ar.nvp("monster", goblin);
} // The archive completes its output when destroyed
```

```json
{
    "monster": {
        "name": "Goblin",
        "health": 30,
        "loot": [
            "dagger",
            "coin"
        ]
    }
}
```

Loading is the same call on an input archive:

```cpp
Monster monster;
vide::JSONInputArchive ar(stream);
ar.nvp("monster", monster);
```

Other archives take the same serializers: `BinaryOutputArchive` from `vide/archive/binary.hpp`, ...

### Adding vide to a project

```cmake
# CPM
CPMAddPackage("gh:cpplibv/vide@4.0.0")

# or as a subdirectory
add_subdirectory(vide)

# or as an installed package
find_package(vide 4 REQUIRED)

target_link_libraries(my_app PRIVATE vide::vide)
```

Without CMake, add `include/` to the include path and compile with `-freflection`.

## Writing serializers

### Member functions

```cpp
struct Player {
	std::string name;
	int score;

	template <class Archive> void serialize(Archive& ar) {
		ar.nvp("name", name);
		ar.nvp("score", score);
	}
};
```

When saving and loading differ, split it into `save` and `load`:

```cpp
struct Inventory {
	std::vector<Item> items;
	std::size_t totalWeight = 0; // Derived, not stored

	template <class Archive> void save(Archive& ar) const {
		ar.nvp("items", items);
	}

	template <class Archive> void load(Archive& ar) {
		ar.nvp("items", items);
		totalWeight = computeWeight(items);
	}
};
```

Private serializers need `friend class vide::access;`.

### Types you cannot modify

Specialize `vide::serializer<T>`:

```cpp
template <>
struct vide::serializer<Point> {
	template <class Archive>
	static void serialize(Archive& ar, Point& p, std::uint32_t /*version*/) {
		ar.nvp("x", p.x);
		ar.nvp("y", p.y);
	}
};
```

### Versioning

```cpp
struct Config {
	static constexpr std::uint32_t serialize_class_version = 2;

	int threads;
	int timeoutMs;

	template <class Archive> void serialize(Archive& ar, std::uint32_t version) {
		ar.nvp("threads", threads);
		if constexpr (Archive::is_input) {
			if (version < 2) {
				ar.template nvp_ignore<int>("legacyFlag"); // Removed in version 2
				timeoutMs = ar.template nvp_load<int>("timeoutSec") * 1000;
				return;
			}
		}
		ar.nvp("timeoutMs", timeoutMs);
	}
};
```

The version is stored once per type per archive. A `vide::serializer<T>` specialization can declare
`serialize_class_version` too.

An archive wide version is opt-in: `ar.archive_version(n)` as the first call, on save and load alike, then
`ar.archive_version()` in any serializer; 0 when the archive has none.

```cpp
const std::uint32_t version = ar.archive_version(3); // Load: the stored version, rejecting a newer one is up to you
ar.nvp("scene", scene);

// In any serializer below
if (ar.archive_version() < 2)
	...
```

### Archive API

| Call | Meaning |
|---|---|
| `ar.nvp("name", value)` | Serialize a named value; binary archives skip the name |
| `ar(value)` | Serialize an unnamed value; chainable: `ar(a)(b)(c)` |
| `ar.template base_class<B>(this)` | Serialize a base class |
| `ar.template virtual_base_class<B>(this)` | Serialize a virtual base class, once per object |
| `ar.template load<T>()`, `ar.template nvp_load<T>(name)` | Load and return a value; input archives only |
| `ar.template ignore<T>()`, `ar.template nvp_ignore<T>(name)` | Load and discard a value; no-op when saving |
| `ar.defer(value)`, `ar.serializeDeferments()` | Serialize a value later, see [Deferred serialization](#deferred-serialization) |
| `ar.size_tag(n)`, `ar.size_tag()` | Serialize the size of a container, see [Container serializers](#container-serializers) |
| `ar.binary_data(data, n)` | Serialize `n` elements as one block of raw memory; binary archives only |
| `ar.archive_version(n)`, `ar.archive_version()` | Declare and read the archive version, see [Versioning](#versioning) |
| `ar.finish()`, `ar.reset(stream)` | Complete the archive, start over, see [Archives](#archives) |
| `Archive::is_input`, `Archive::is_output` | Direction, for `if constexpr` |
| `Archive::is_text_archive`, `Archive::is_binary_archive` | Named nodes (JSON, XML) or raw bytes |

### Container serializers

```cpp
template <class T>
struct vide::serializer<Ring<T>> {
	template <class Archive>
	static void serialize(Archive& ar, Ring<T>& ring, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar.size_tag(ring.size());
			for (const T& element : ring)
				ar(element);
		} else {
			const auto size = ar.size_tag(); // Untrusted
			ring.clear();
			ring.reserve(ar.template claim_reserve_budget<T>(size));
			for (std::size_t i = 0; i < size; ++i)
				ar(ring.emplace_back());
		}
	}
};
```

- `ar.size_tag(n)` comes before the elements. Text archives store no size, they count the children of the node
- A loaded size comes from the input: reserve what `claim_reserve_budget<T>(size)` returns, right before the
  reserve, as it spends the budget. Each archive has one, `VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER` times the input size
- Contiguous plain values can go in one block on binary archives:

```cpp
if constexpr (Archive::template supports_binary<T>) {
	ar.template validate_read_size<T>(size); // Throws unless the rest of the input holds size elements
	buffer.resize(size);
	ar.binary_data(buffer.data(), size);
}
```

`supports_binary<T>` holds for arithmetic types except `bool`, and for enums with no domain or an unbounded one.

### Deferred serialization

Each pointer in a chain adds a level of recursion, so a long linked structure can overflow the stack.
`ar.defer(value)` postpones a value to the next `ar.serializeDeferments()`:

```cpp
struct Node {
	std::vector<std::shared_ptr<Node>> edges;

	template <class Archive> void serialize(Archive& ar) {
		ar.defer(edges); // Serialized by serializeDeferments(), one node at a time
	}
};

ar.nvp("nodes", nodes);
ar.serializeDeferments();
```

Save and load have to call `serializeDeferments()` at the same point. `ar.finish()` serializes the ones still pending.

## Archives

| Header | Archives | |
|---|---|---|
| `vide/archive/json.hpp` | `JSONOutputArchive`, `JSONInputArchive` | |
| `vide/archive/xml.hpp` | `XMLOutputArchive`, `XMLInputArchive` | |
| `vide/archive/binary.hpp` | `BinaryOutputArchive`, `BinaryInputArchive` | Fastest, most compact; same endianness only |
| `vide/archive/portable_binary.hpp` | `PortableBinaryOutputArchive`, `PortableBinaryInputArchive` | Big endian on every machine |
| `vide/archive/proxy_archive.hpp` | `ProxyArchive<CRTP, Ar>` | Base for [proxy archives](#proxy-archives) |
| `vide/archive/fwd.hpp` | All of the above | Forward declarations only |

`ar.finish()` serializes the pending deferred values and closes the document. The destructor does the same, but
has to swallow errors. `ar.reset(stream)` starts over on a stream, keeping the options and the allocated memory;
it also recovers an archive after an exception:

```cpp
std::ostringstream os;
vide::JSONOutputArchive ar(os);
for (const Message& message : messages) {
	ar.nvp("message", message);
	ar.finish();
	send(os.str());
	os.str({});
	ar.reset(os); // The next message shares no pointers or class versions with this one
}
```

Input archives load from the current position of the stream.

### Text archives

- Every value is a node, named by `ar.nvp()` or `value0`, `value1`, ... in its parent. A container is a JSON array
  or an XML element with `size="dynamic"`, a minimal type a bare value
- Named values load by name, in any order or not at all; unnamed ones in sequence
- Floating point values are written in the shortest form that loads back exactly
- `char` and `char8_t` strings are text, other character types numbers: `std::wstring` is an array
- XML cannot store a NUL character, and `ar.nvp()` names have to be valid XML names: `"1st"` throws
- Malformed input, a value of the wrong type or out of range throws `vide::Exception`

Options are aggregates:

```cpp
vide::JSONOutputArchive json(os, {.indent_length = 2});
vide::XMLOutputArchive xml(os, {.indent = false, .type_attributes = true});
```

| `JSONOutputArchive::Options` | Default | |
|---|---|---|
| `max_decimal_places` | all | Digits after the decimal point of floating point values |
| `indent_char` | `' '` | `' '`, `'\t'`, `'\n'` or `'\r'` |
| `indent_length` | `4` | Indent characters per level; `0` still puts every value on its own line |

| `XMLOutputArchive::Options` | Default | |
|---|---|---|
| `precision` | `0` | Significant digits of floating point values; `0` is the shortest exact form |
| `indent` | `true` | Indent the elements |
| `type_attributes` | `false` | A `type` attribute naming the C++ type of each object and string |
| `size_attributes` | `true` | The `size="dynamic"` attribute of containers |

### Binary archives

- Raw bytes, no names, no header; container sizes are `VIDE_SIZE_TYPE`
- The data is as portable as its types: `long` is 4 bytes on Windows, 8 on Linux. Prefer `std::int64_t` and co.
- Input streams have to be seekable; open files with `std::ios::binary`
- Truncated input, a failed write and a `bool` byte other than `0` and `1` throw `vide::Exception`

Portable binary stores big endian on every machine and needs IEEE 754 floating point.

## Supported types

Arithmetic types, enums and C arrays work out of the box, everything else needs its header.

| Header in `vide/type/` | Types |
|---|---|
| `std_vector`, `std_inplace_vector`, `std_array`, `std_deque`, `std_list`, `std_forward_list`, `std_valarray` | Sequence containers |
| `std_map`, `std_set`, `std_unordered_map`, `std_unordered_set` | Associative containers, `multi` variants included |
| `std_flat_map`, `std_flat_set` | `std::flat_(multi)map`, `flat_(multi)set` |
| `std_queue`, `std_stack` | Container adaptors, `priority_queue` included |
| `std_string`, `std_pair`, `std_tuple`, `std_optional`, `std_variant`, `std_expected` | Utilities |
| `std_atomic`, `std_bitset`, `std_chrono`, `std_complex`, `std_filesystem`, `functional` | Other std types |
| `memory` | `unique_ptr`, `shared_ptr`, `weak_ptr`, custom smart pointers |
| `polymorphic` | Smart pointers to polymorphic types |
| `sealed` | Smart pointers into sealed hierarchies |
| `boost_flat_map`, `boost_flat_set` | `boost::container::flat_(multi)map`, `flat_(multi)set` |
| `reflection` | Reflection based serialization |

### Custom smart pointers

Specialize `vide::smart_ptr_traits` (`vide/smart_ptr_traits.hpp`), and the pointer works like the std ones,
polymorphic and sealed pointees included. A pointer that owns an object made by `new` adopts it:

```cpp
template <class T>
struct vide::smart_ptr_traits<my::intrusive_ptr<T>> {
	using element_type = T;
	static constexpr bool shared = true; // Saved once, every ref to it loads the same object
	static my::intrusive_ptr<T> adopt(T* element) { return my::intrusive_ptr<T>(element); }
};
```

A pointer with an owner of its own, like `std::shared_ptr`, makes and shares the object instead; see
`vide/smart_ptr_traits.hpp`.

## Validation and security

vide treats input as untrusted:

- Allocations are bounded by the input size: a forged size cannot exhaust memory
- Shared pointers are checked against the type they were first loaded as
- Containers with unique keys reject duplicate keys
- A binary `bool` has to be `0` or `1`, a `std::u8string` valid UTF-8
- Enum domains, key validators and validators check the rest of the data model, on save and load

### Validators

```cpp
template <class Archive> void serialize(Archive& ar) {
	ar.nvp("owner", owner, ar.notnull);
	ar.nvp("tags", tags, ar.notempty, ar.maxsize(16));
	ar.nvp("children", children, ar.each(ar.notnull));
	ar.nvp("cache", cache, ar.indirect_maxsize(1024));
	ar.nvp("name", name, ar.utf8);
}
```

| Validator | Passes when |
|---|---|
| `notnull` | `var` converts to `true`; for a range, every element does |
| `notnullrange` | Every element converts to `true`, also for a range that converts to `bool` itself |
| `notempty` | `!var.empty()` |
| `maxsize(n)`, `minsize(n)` | `var.size() <= n`, `var.size() >= n` |
| `indirect(v)` | `!var \|\| v(*var)` |
| `indirect_maxsize(n)` | `!var \|\| var->size() <= n` |
| `each(v)` | `v(item)` for every item |
| `utf8` | `var` is valid UTF-8; `std::string`, `std::vector<char>`, ... |

Validators are members of every archive (`ar.notnull`) and of the `vide` namespace (`vide::notnull`). They run
before saving and after loading; a failure throws `vide::Exception`. A custom validator is a callable that throws:

```cpp
struct is_odd {
	static void operator()(int value) {
		if (value % 2 == 0)
			throw vide::Exception("Value must be odd");
	}
};

ar.nvp("seed", seed, is_odd{});
```

`ar.verify(condition, message)` throws in place for one-off checks.

### Key validation

A `validate(key)` member on the comparator, key equality or hash of a container checks every key before saving
it and before inserting a loaded one:

```cpp
struct PortLess : std::less<int> {
	void validate(int port) const {
		if (port < 1 || port > 65535)
			throw vide::Exception("Port out of range");
	}
};

std::map<int, Service, PortLess> services;

static_assert(vide::key_validator<PortLess, int>); // <vide/concept.hpp>: a typo in validate() would skip it silently
```

### Enum domains

An annotation declares the valid values of an enum, checked on save and load:

```cpp
#include <vide/enum.hpp>

enum class [[=vide::enumerators]] Mode { read = 1, write = 4 };      // Valid: 1, 4
enum class [[=vide::unbounded]] Flags : std::uint8_t { a = 1, b = 2 }; // Valid: any value
enum class [[=vide::max_value(100)]] Percent : std::uint8_t {};        // Valid: [0, 100]
enum class Color { red, green, blue, count [[=vide::end_value]] };    // Valid: [0, count)
enum class Level { low, high [[=vide::max_value]] };                   // Valid: [0, high]
enum class [[=vide::valid_if([](auto e) { return std::to_underlying(e) % 2 != 0; })]] Odd {};
```

`vide::end_value(N)` gives `[0, N)`. An enum you cannot annotate gets its domain from a specialization:

```cpp
template <>
constexpr inline auto vide::enum_domain_of<lib::Color> = vide::end_value(lib::Color::count);
```

An enum without a domain accepts its enumerators, or any value if it has none (`enum class Handle : std::uint32_t {};`).
`VIDE_STRICT_ENUM_DOMAIN=1` requires a domain on every serialized enum, `VIDE_RELAXED_ENUM_DOMAIN=1` accepts any value.

## Proxy archives

A proxy wraps an archive and can intercept any type at any depth. Serializers see the proxy type, so they can
read context from it too.

```cpp
template <typename Ar>
struct RedactingProxy : vide::ProxyArchive<RedactingProxy<Ar>, Ar> {
	using Base = vide::ProxyArchive<RedactingProxy<Ar>, Ar>;
	using Base::Base;
	using Base::process_as;

	template <class As>
	void process_as(As& as, const Password&) {
		as.process_as(as, std::string("***"));
	}
};

vide::JSONOutputArchive ar(os);
RedactingProxy<vide::JSONOutputArchive> proxy(ar);
proxy.nvp("login", login); // Every Password is written as "***"
```

- Pointers to registered polymorphic types and deferred values go to the underlying archive; pointers into sealed
  hierarchies stay in the proxy. To see deferred values, intercept `vide::DeferredData<T>` and serialize in place
- `finish()` and `reset(stream)` are called on the archive itself
- `static constexpr bool enforce_validation = false;` turns validation off

The tags created by the archive API reach `process_as` too:

| Tag | Created by | Members |
|---|---|---|
| `vide::BaseClass<B>`, `vide::VirtualBaseClass<B>` | `ar.base_class<B>(this)`, `ar.virtual_base_class<B>(this)` | `base_ptr` |
| `vide::DeferredData<T>` | `ar.defer(value)` | `value` |
| `vide::SizeTag<S>` | `ar.size_tag(n)` | `size` |
| `vide::BinaryData<N>` | `ar.binary_data(data, n)` | `data` (`void*`), `size` in elements of `N` bytes |
| `vide::MapItem<K, V>` | map serializers, one per entry | `key`, `value` |

`T`, `S`, `K` and `V` are const or references as the direction needs: `SizeTag<size_type>` when saving,
`SizeTag<size_type&>` when loading.

## Reflection

```cpp
#include <vide/type/reflection.hpp>

struct [[=vide::reflect]] Settings {
	static constexpr std::uint32_t serialize_class_version = 1;

	[[=vide::notnull]] std::shared_ptr<Theme> theme;
	int fontSize = 12;
	std::string language;
};
```

Public bases come first, as `ar.base_class<B>(this)` would; empty bases without a serializer are skipped,
non-public ones do not compile. Then every non-static data member, by name, with its validator annotations.
Derived classes opt in on their own.

## Polymorphism

```cpp
#include <vide/type/polymorphic.hpp>

struct Shape {
	virtual ~Shape() = default;
	template <class Archive> void serialize(Archive&) {}
};

struct Circle : Shape {
	float radius;

	template <class Archive> void serialize(Archive& ar) {
		ar.template base_class<Shape>(this);
		ar.nvp("radius", radius);
	}
};

VIDE_REGISTER_TYPE(Circle)
```

A smart pointer to any public base of `Circle` now round trips it as a `Circle`. A base the object holds more than
once is ambiguous: saving or loading through it throws.

Types are stored by qualified name (`shapes::v2::Circle`). `VIDE_REGISTER_TYPE_WITH_NAME("circle", Circle)` gives one
explicitly: template specializations, local types and types in unnamed namespaces need it, and it keeps the data
stable across renames. Register after including the archive headers. `VIDE_REGISTER_DYNAMIC_INIT` covers shared
libraries.

### Sealed hierarchies

A sealed class lists every type its pointers may hold; they serialize without registration:

```cpp
#include <vide/sealed.hpp>

struct Move;
struct Attack;

struct [[=vide::sealed{^^Move, ^^Attack}]] Command {
	virtual ~Command() = default;
};
```

- The annotation goes on the root, once per hierarchy, listing every type nested ones included, and the root itself
  if it is saved. Pointers to any class of the hierarchy work, through proxy archives too
- `vide/sealed.hpp` holds the annotation only; the code serializing the pointers includes `vide/type/sealed.hpp`
- A type is stored as its position, 1 for the first, 0 for null: append new types to the end. A removed one leaves
  `^^void` behind (`vide::sealed{^^Move, ^^void, ^^Attack}`)
- Saving a type outside the list throws

## Minimal serialization

A minimal type is stored as one bare value: `"id": 5` instead of `"id": {"value0": 5}`.

```cpp
struct Id {
	std::int32_t value;

	template <class Archive> std::int32_t& serialize_minimal(Archive&) {
		return value;
	}
};
```

`save_minimal` / `load_minimal` cover asymmetric cases. A `vide::serializer<T>` specialization opts in with
`static constexpr bool minimal = true;`:

```cpp
template <>
struct vide::serializer<Id> {
	static constexpr bool minimal = true;

	template <class Archive>
	static void serialize(Archive& ar, Id& id, std::uint32_t) {
		ar(id.value); // Exactly one unnamed value
	}
};
```

> [!IMPORTANT]
> A minimal `serialize` makes **exactly one unnamed `ar(value)` call**. A minimal type has no node of its own, so
> anything more lands in the enclosing object.

## Configuration

Define these before including vide, or project wide.

| Macro | Default | |
|---|---|---|
| `VIDE_SIZE_TYPE` | `std::uint32_t` | Type of stored container sizes |
| `VIDE_POLYMORPHIC_ID_TYPE` | `std::uint16_t` | Type of stored polymorphic ids |
| `VIDE_SEALED_ID_TYPE` | `std::uint8_t` | Type of stored sealed positions; bounds a sealed list to 255 types |
| `VIDE_SMART_PTR_MAX_SIZE` | 4 pointers | Largest trackable smart pointer, in bytes |
| `VIDE_STRICT_ENUM_DOMAIN` | `0` | Enums without a domain do not compile |
| `VIDE_RELAXED_ENUM_DOMAIN` | `0` | Enums without a domain accept any value |
| `VIDE_DIAGNOSTIC_COLORS` | `0` | ANSI colored type names in compile errors |
| `VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER` | `8` | Reservation budget, as a multiple of the input size |
| `VIDE_XML_ROOT_TAG_NAME` | `"root"` | Root element of XML archives |
| `VIDE_CLASS_VERSION_TAG_NAME` | `"vide_class_version"` | Name of stored class versions in text archives |
| `VIDE_ARCHIVE_VERSION_TAG_NAME` | `"vide_archive_version"` | Name of the stored archive version in text archives |
| `VIDE_FUNCTION_NAME_*` | `serialize`, `save`, ... | Names of the member serialization functions |
| `VIDE_FORCE_INLINE` | always inline | On the archive plumbing, for shallower debug stacks; empty turns it off |

CMake options, on by default when vide is the top level project: `VIDE_BUILD_TESTS`, `VIDE_BUILD_SANDBOX`,
`VIDE_BUILD_DOC`, `VIDE_INSTALL`.

## Relation to cereal

vide is a fork of [USCiLab/cereal](https://github.com/USCiLab/cereal). It keeps cereal's model and most of its
caveats, but is **not compatible** with it, neither the API nor the data. Compared to cereal, vide:

- fixes several deserialization vulnerabilities
- adds proxy archives, validators, enum domains and reflection
- has a single entry point (`vide::serializer<T>`) and a dependent name archive API (`ar.nvp(...)`)
- compiles faster

Upstream fixes are ported by hand, up to cereal `22a1b369` (2026-07-24).

## Migration guide

### From cereal

1. `cereal` namespace, `<cereal/...>` includes and `CEREAL_*` macros become `vide`, `<vide/...>` and `VIDE_*`.
   Type headers live in `type/`, the std ones with an `std_` prefix: `types/vector.hpp` -> `type/std_vector.hpp`
2. Free `serialize` / `save` / `load` functions become `vide::serializer<T>` specializations
3. `ar(a, b, c)` becomes `ar(a)(b)(c)`; `CEREAL_NVP(x)` and `cereal::make_nvp("x", x)` become `ar.nvp("x", x)`;
   `cereal::base_class<B>(this)` becomes `ar.template base_class<B>(this)`, `cereal::defer(x)` becomes `ar.defer(x)`
4. `CEREAL_CLASS_VERSION(T, n)` becomes `static constexpr std::uint32_t serialize_class_version = n;`
5. `load_and_construct` is gone; types are default constructed (`vide::access` reaches private constructors)
6. vide cannot read data written by cereal

### From vide 3.x

- `vide/archives/` becomes `vide/archive/`, `vide/types/` becomes `vide/type/`
- Free serialization functions become `vide::serializer<T>` specializations
- `VIDE_CLASS_VERSION` becomes `serialize_class_version`; versioned serializers without one no longer store a
  version, re-save their data
- Code using polymorphic pointers or `VIDE_REGISTER_TYPE` includes `vide/type/polymorphic.hpp`
- `VIDE_REGISTER_TYPE_WITH_NAME(T, "name")` becomes `VIDE_REGISTER_TYPE_WITH_NAME("name", T)`;
  drop `VIDE_REGISTER_POLYMORPHIC_RELATION`
- A custom smart pointer serializer becomes a [`vide::smart_ptr_traits`](#custom-smart-pointers) specialization
- `ar(vide::make_nvp("x", x))` and `ar(VIDE_NVP(x))` become `ar.nvp("x", x)`
- `ar(vide::base_class<B>(this))` becomes `ar.template base_class<B>(this)`, the same for `virtual_base_class`
- `ar(vide::defer(x))` becomes `ar.defer(x)`; `ar(vide::binary_data(p, n * sizeof(T)))` becomes `ar.binary_data(p, n)`
- `saveBinary(data, bytes)` / `loadBinary(data, bytes)` become `ar.binary_data(data, size)`
- `IgnoreNVP` and `ignores_nvp` become `is_binary_archive`
- Custom text archives provide public `setNextName`, `startNode` and `finishNode`; custom binary input archives
  rename `maximumBinaryReadSize()` to `unread_bytes()`
- `using serialize_enable_reflection = void;` becomes `[[=vide::reflect]]` on the class; reflected classes with
  bases change their data
- Portable binary takes no options and drops its byte order marker. Big endian 3.x data loads after
  `stream.ignore(1)` unless it holds C arrays; other data has to be re-saved
- JSON and XML options are aggregates: `JSONOutputArchive::Options(2, IndentChar::space, 2)` becomes
  `{.max_decimal_places = 2, .indent_length = 2}`, `Options::NoIndent()` becomes `{.indent_length = 0}`,
  `XMLOutputArchive::Options().indent(false).outputType(true)` becomes `{.indent = false, .type_attributes = true}`
- `saveBinaryValue` / `loadBinaryValue` of the text archives are gone; the base64 strings they wrote decode with
  `vide/external/base64.hpp`
- `ar.template safe_to_reserve<T>(size)` becomes `ar.template claim_reserve_budget<T>(size)`; `ranged(v)` becomes `each(v)`
- Enum domain enumerators become annotations: `enum class E { a, b, serialize_end_value }` becomes
  `enum class E { a, b, count [[=vide::end_value]] }` or `enum class [[=vide::enumerators]] E { a, b }`, the same
  for `serialize_max_value` and `serialize_unbounded` (`[[=vide::unbounded]]` on the enum). The `serialize_enum_*`
  functions become `vide::enum_domain_of<E>` specializations, `VIDE_STRICT_ENUM_VALUE_SET` is `VIDE_STRICT_ENUM_DOMAIN`
- Enums without a domain accept their enumerators only: annotate bit flags with `[[=vide::unbounded]]`, or define
  `VIDE_RELAXED_ENUM_DOMAIN=1`

## Roadmap

- Error reports with the serialization stack and archive position, also for validation
- Visitor / foreach algorithms over serializable types
- Scoped versions: `ar.scope_version(...)`, a version for a part of the archive

## Release notes

### 4.0.0 (experimental)

- Breaking: `vide::serializer<T>` is the only entry point; free `serialize`, `save`, `load` and `*_minimal` functions are ignored
- Breaking: Archive headers move to `vide/archive/`, type headers to `vide/type/`
- Breaking: Every header requires static reflection (`-freflection`)
- Breaking: `vide.hpp` and the archives no longer include `type/polymorphic.hpp`, `type/std_queue.hpp` no longer `type/functional.hpp`
- Breaking: Remove `VIDE_CLASS_VERSION`, use `serialize_class_version`
- Breaking: Remove `vide::NameValuePair`, `make_nvp`, `VIDE_NVP` and `vide/nvp.hpp`, use `ar.nvp("name", value)`
- Breaking: Remove `vide::defer`, `binary_data`, `make_size_tag` and `make_map_item`, use `ar.defer(value)` and `ar.binary_data(data, size)`
- Breaking: Remove the `IgnoreNVP` archive flag, the `ignores_nvp` trait and the `THREAD_SAFE` option
- Breaking: Rename the tags `vide::base_class` and `virtual_base_class` to `vide::BaseClass` and `VirtualBaseClass`
- Breaking: `vide::BinaryData` is templated on the element size and counts elements
- Breaking: Rename `ranged(v)` to `each(v)`, `vide::arithmetic` to `vide::Arithmetic`, `safe_to_reserve<T>()` to `claim_reserve_budget<T>()`, `vide::util::demangledName<T>()` to `vide::util::type_name<T>`
- Breaking: Map serialization covers the std and boost maps only, not every type with a `mapped_type`
- Breaking: Enum value sets become enum domains: annotations or `vide::enum_domain_of` specializations; `VIDE_STRICT_ENUM_DOMAIN` replaces `VIDE_STRICT_ENUM_VALUE_SET`
- Breaking: Enums without a domain accept their enumerators only; `VIDE_RELAXED_ENUM_DOMAIN=1` accepts any value
- Breaking: `[[=vide::reflect]]` replaces `using serialize_enable_reflection = void` and is not inherited
- Breaking: Custom smart pointers specialize `vide::smart_ptr_traits` instead of writing serializers; `vide::SmartPtrTag` is removed
- Breaking: Remove `VIDE_REGISTER_POLYMORPHIC_RELATION`; registered types convert to their public bases on their own
- Breaking: `VIDE_REGISTER_TYPE_WITH_NAME` takes the name first; template specializations, local types and types in unnamed namespaces need it
- Breaking: Misused `VIDE_REGISTER_TYPE` is a compile error: a type without virtual functions, before any archive, or that no archive can serialize
- Breaking: Loading a `std::unique_ptr<T, D>` with a non-default deleter is a compile error
- Breaking: A polymorphic pointer through a base the object holds more than once throws
- Breaking: Text archives make `setNextName`, `startNode` and `finishNode` public, the other internals private
- Breaking: JSON and XML options are aggregates for designated initializers
- Breaking: Remove `saveBinaryValue` / `loadBinaryValue` from the text archives, `saveBinary` / `loadBinary` from the binary ones
- Breaking: Remove `std::nullptr_t` support from JSON and XML
- Breaking: XML throws on saving an invalid XML name
- Breaking: Rename `maximumBinaryReadSize()` of binary input archives to `unread_bytes()`
- Breaking: Remove the options of portable binary
- Data: Versioned serializers without `serialize_class_version` store no version
- Data: `VIDE_REGISTER_TYPE` stores the qualified name of the type, not the macro argument as written
- Data: Reflected classes serialize their public bases
- Data: Portable binary is always big endian, without a byte order marker; C arrays no longer come out reversed
- Data: XML writes floating point values in the shortest exact form; older data still loads
- Data: In JSON and XML, `std::stack`, `std::queue` and `std::priority_queue` (empty comparator) have no node of their own
- Data: In JSON and XML, `std::u8string` is text
- Data: In text archives the name of a deferred value or a repeated virtual base no longer lands on the next unnamed value
- Add: `ar.archive_version(n)`, one opt-in version for the whole archive
- Add: `ar.finish()` and `ar.reset(stream)`
- Add: Sealed hierarchies, `[[=vide::sealed{^^Move, ^^Attack}]]`: pointers serialize without registration; `VIDE_SEALED_ID_TYPE`
- Add: Key validation through a `validate(key)` member on comparators, key equality and hashes; `vide::key_validator`
- Add: `utf8` validator; `std::u8string` has to be valid UTF-8
- Add: `[[=vide::enumerators]]` enum domain; `vide/enum.hpp` with the domain annotations only
- Add: `static constexpr bool minimal = true` for `vide::serializer<T>` specializations
- Add: Reflection based serialization of bit-fields
- Add: `std::flat_map`, `flat_multimap`, `flat_set`, `flat_multiset`, `inplace_vector`, `expected`, `unexpected`, `filesystem::path`, comparator and `std::hash` serializers
- Add: boost `flat_multiset` serializer
- Add: `vide/archive/fwd.hpp`
- Add: `VIDE_FORCE_INLINE` and `VIDE_DIAGNOSTIC_COLORS`
- Add: A polymorphic type registered under a name another type has throws
- Improve: Faster compilation, shallower call stacks, faster portable binary on little endian
- Improve: Misuse is a single compile error naming the types: missing serializer, incomplete type, clashing serializers, enum domains, raw pointers, `std::unique_ptr<T[]>`, missing polymorphic or sealed header
- Improve: Exception messages name types without default template arguments, bitset and variant load errors the sizes
- Improve: Proxy archives can intercept container sizes (`vide::SizeTag`)
- Improve: A loaded `std::shared_ptr` shares one allocation with its control block
- Improve: Loading a `std::bitset` rejects set bits past its size and bit strings of another length
- Improve: Boost `flat_set` and `flat_multiset` reserve up front
- Improve: JSON input reads unseekable streams and parses iteratively
- Improve: Faster text archive output; a failed JSON write throws
- Improve: An XML output archive left by an exception writes nothing
- Fix: `ar.each()` on output archives; `each`, `indirect` and `indirect_maxsize` as reflection annotations
- Fix: `notnull` on a `std::optional` checks the optional, not its value
- Fix: Reflection dropped validator annotations constrained to the member type
- Fix: `enforce_validation = false` still ran the validators passed to `ar()` and `ar.nvp()`
- Fix: Assertion failures in debug builds when a shared pointer save or load threw
- Fix: A polymorphic smart pointer keeps its value when loading it throws
- Fix: `enable_shared_from_this` of objects loaded through a polymorphic `std::shared_ptr`
- Fix: Loading a `std::list` past the reserve budget appended to its old elements
- Fix: `std::vector<bool>` reserved an eighth of the memory it needs
- Fix: A container larger than `VIDE_SIZE_TYPE` saved a truncated size; it throws
- Fix: Forged container sizes could get past the allocation bounds with a 64 bit `VIDE_SIZE_TYPE` or in 32 bit builds
- Fix: `std::forward_list` with a 64 bit `VIDE_SIZE_TYPE`
- Fix: `std::bitset` text data from a 64 bit `unsigned long` platform failed to load on a 32 bit one
- Fix: Possible hash collision between class versions
- Fix: `long long` JSON loading on Linux
- Fix: Text archives truncated out of range integers (`300` into an `std::int8_t` as `44`); they throw
- Fix: JSON assertion failures and undetected errors on malformed input; parse errors report their offset
- Fix: XML crashed on input with too few elements, accepted `12abc` as `12` and invalid bools as `false`
- Fix: JSON strings cut at a NUL character; XML throws on them
- Fix: XML `long double` precision and locale dependent numbers
- Fix: Wide strings and `wchar_t`, `char8_t`, `char16_t`, `char32_t` in XML, wide strings in JSON
- Fix: An empty JSON output archive wrote nothing instead of `{}`
- Fix: In JSON the name of an array element landed on the next unnamed value
- Fix: A second `serializeDeferments()` serialized earlier deferred values again
- Fix: Proxy archives preferred their forwarding `process_as` over a derived proxy's overload for const types
- Fix: `type/std_queue.hpp` missed the serializer of the default container of `std::priority_queue`
- Fix: Linux build
- Build: `CMAKE_COLOR_DIAGNOSTICS` and `CMAKE_LINKER_TYPE` replace `VIDE_FORCE_COLORED_OUTPUT` and `VIDE_ALTERNATIVE_LINKER`
- Build: Opt-in `VIDE_BUILD_PERFORMANCE_COMPARISON` replaces `VIDE_SKIP_PERFORMANCE_COMPARISON`; new opt-in `VIDE_BUILD_PORTABILITY_TEST`, `VIDE_COVERAGE`
- Build: Package files install to `share/cmake/vide`; the default build type is set only for top level builds
- Build: Remove the `update-doc` target

### 3.1.0

- Breaking: Require C++26 and CMake 3.24
- Breaking: Duration and time_point serialization is minimal
- Breaking: Remove `AllowEmptyClassElision` and pkg-config file generation
- Add: Reflection based serialization in `types/reflection.hpp`, with validator annotations on members
- Add: Validators `indirect`, `indirect_maxsize`, `ranged` and `minsize`
- Fix: Multi-container deserialization order for equal keys
- Build: Improved CMake scripts, stricter warnings, every public header compiles standalone
- Sync: Upstream cereal up to `22a1b369` (2026-07-24)

### 3.0.2

- Breaking: Move `vide/types/base_class.hpp` to `vide/base_class.hpp`
- Fix: Missing `base_class` include

### 3.0.1

- Add: `base_class` / `virtual_base_class` dependent names on proxy archives

### 3.0.0

- Breaking: New `shared_ptr` and polymorphic data representation
- Breaking: No empty node for a repeated virtual base in text archives
- Breaking: Std type serializer headers gain an `std_` prefix
- Security: Shared pointers can no longer be manipulated into pointing at a different type after loading
- Add: Generic smart pointer support
- Add: `serialize_minimal()` as a shorthand for `save_minimal` / `load_minimal`
- Add: `notnullrange` validator, element checks for `notnull`, validators on NVPs
- Add: Duplicate key detection when loading containers with unique keys
- Add: boost `flat_set` and `flat_map` serializers
- Add: `ar.base_class<B>(this)` and `ar.virtual_base_class<B>(this)` dependent names
- Add: `VIDE_POLYMORPHIC_ID_TYPE`, defaults to `std::uint16_t`
- Improve: Reworked polymorphic serialization

### 2.5.0

- Security: Enum value sets, verified on save and load; `VIDE_STRICT_ENUM_VALUE_SET`
- Add: Validators `notnull`, `notempty`, `maxsize` and `ar.verify(condition, message)`
- Add: `ar.ignore<T>()`, `ar.nvp_ignore<T>(name)`, `ar.load<T>()` and `ar.nvp_load<T>(name)`
- Sync: Upstream cereal and several upstream PRs; updated RapidJSON and RapidXML

### 2.4.0

- Breaking: Rename `VIDE_XML_STRING_VALUE` to `VIDE_XML_ROOT_TAG_NAME`
- Breaking: Remove `operator<<`, `operator>>` and `operator&`
- Security: Binary `bool` rejects values other than `0` and `1`
- Add: Static `serialize_class_version` member and `VIDE_CLASS_VERSION_TAG_NAME`

### 2.3.0

- Breaking: Serialized data format changed
- Security: Bounded memory reservation during deserialization: `ar.safe_to_reserve<T>()`, `ar.validate_read_size<T>()`
- Add: Archive traits `is_binary_archive`, `size_type`, `supports_binary<T>`, and `ar.size_tag()`
- Improve: Faster compilation, modernized type traits

### 2.2.x

- Breaking: Remove specialization based disambiguation of duplicate serializers
- Add: `*_minimal` for any type, const reference returns, recursive minimal and rvalue `load_minimal` parameters

### 2.1.0 and earlier

- Fork from cereal and rename to vide
- Breaking: Remove `load_and_construct`, prologue / epilogue functions, multi-value `ar(a, b, c)` and `UserDataAdapter`
- Add: Proxy archives and the `process_as` customization point
- Add: Dependent name API `ar.nvp("name", value)` and the `IgnoreNVP` archive flag
- Improve: Movable archives, archive templates, no more `VIDE_SETUP_ARCHIVE_TRAITS`
- Improve: Finer grained headers: `nvp.hpp`, `access.hpp`, `binary_data.hpp`, `size_tag.hpp`, ...

## Known issues

See [KNOWN_ISSUES.md](KNOWN_ISSUES.md).

## License

BSD 3-Clause, see [LICENSE](LICENSE). Bundled third-party code in `include/vide/external` keeps its own license.
