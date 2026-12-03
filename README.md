# vide

**A header-only C++26 serialization library.**

Turn arbitrary C++ types into JSON, XML, compact binary or portable binary and back again.
Fast, hardened against malicious input, easy to extend and free of external dependencies.

![C++26](https://img.shields.io/badge/C%2B%2B-26-blue)
![header-only](https://img.shields.io/badge/header--only-yes-brightgreen)
![version](https://img.shields.io/badge/version-4.0.0--experimental-orange)
![license](https://img.shields.io/badge/license-BSD--3--Clause-lightgrey)
[![CI](https://github.com/cpplibv/vide/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/cpplibv/vide/actions/workflows/ci.yml)
[![API reference](https://img.shields.io/badge/docs-doxygen-blue)](https://cpplibv.github.io/vide/)
[![coverage](https://img.shields.io/badge/coverage-report-blue)](https://cpplibv.github.io/vide/coverage/)

> [!WARNING]
> **v4.0.0 is experimental.** It reworks the serialization entry point and the archive internals.
> The API may still change before v4 is final, and the data of several archives and serializers
> changed (see [Release notes](#release-notes)). The latest non-experimental release is **v3.1.0**.

## Features

- **Header-only, no dependencies** - RapidJSON and RapidXML are bundled
- **Four archive formats** - JSON, XML, binary and endian aware portable binary
- **Standard library coverage** - containers, smart pointers, `optional`, `variant`, `chrono` and more, plus boost flat containers
- **Secure by design** - bounded allocations, read size checks, enum domains, smart pointer type checks
- **Validators** - `ar.nvp("items", items, ar.notempty, ar.maxsize(64))`
- **Proxy archives** - intercept, rewrite or annotate values anywhere in the serialization tree
- **Reflection** - serialize aggregates without boilerplate using C++26 static reflection
- **Versioning** - per class versions, with helpers to skip or convert data written by older versions
- **Polymorphism** - smart pointers to polymorphic bases, also across shared libraries, or registry free through sealed hierarchies
- **Tested** - near 100% line coverage of the library by the unit tests, every archive for every feature ([report](https://cpplibv.github.io/vide/coverage/))

## Requirements

- A C++26 compiler with static reflection (GCC 16+ with `-freflection`; the CMake target adds the flag)
- CMake 3.24+ (only for the CMake integration)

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

Swap in `BinaryOutputArchive` / `BinaryInputArchive` from `vide/archive/binary.hpp` for compact binary
output; the serializers stay the same.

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

Being header-only, copying `include/vide` into a project works too; compile with `-freflection`.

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

Private serializers work too, with `friend class vide::access;`.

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

The version is stored once per type per archive. `serialize_class_version` can also be declared on a
`vide::serializer<T>` specialization.

A single version for the whole archive is opt-in: declare it once and first, before any value, with the same call on save
and load. Every serializer reads it with `ar.archive_version()`, nested ones included; it is 0 when the archive
declared none.

```cpp
// Save: writes 3. Load: returns the stored version; a newer one than 3 loads as is, rejecting it is up to you
const std::uint32_t version = ar.archive_version(3);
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
| `ar.archive_version(n)`, `ar.archive_version()` | Declare the archive version, first thing on the archive; read it anywhere, see [Versioning](#versioning) |
| `ar.finish()`, `ar.reset(stream)` | Complete the archive; start over on a stream, see [Archives](#archives) |
| `Archive::is_input`, `Archive::is_output` | Direction, for `if constexpr` |
| `Archive::is_text_archive`, `Archive::is_binary_archive` | Format: named nodes (JSON, XML) or raw bytes without names |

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

- `ar.size_tag(n)` comes before the elements. Binary archives store it; JSON and XML store none and count the
  children of the node on load, so hand edited data stays loadable. A size beyond `VIDE_SIZE_TYPE` throws
- The loaded size comes from the input, so it is not trusted: `ar.template claim_reserve_budget<T>(size)` is how
  many elements to reserve up front. It draws on one budget per archive, `VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER`
  times the input size, and spends what it returns, so claim only right before a reserve; past it the container
  grows one loaded element at a time
- Contiguous plain values can skip the per element calls on binary archives:

```cpp
if constexpr (Archive::template supports_binary<T>) {
	ar.template validate_read_size<T>(size); // Throws unless the rest of the input holds size elements
	buffer.resize(size);
	ar.binary_data(buffer.data(), size);
}
```

`supports_binary<T>` holds on binary archives for arithmetic types except `bool` (a loaded `bool` is checked
to be `0` or `1`) and for enums with no domain or an unbounded one. Portable binary swaps the bytes of each
element as needed.

### Deferred serialization

Every pointer in a chain adds a level of recursion, so a long linked structure can overflow the stack.
`ar.defer(value)` postpones a value to the next `ar.serializeDeferments()`:

```cpp
struct Node {
	std::vector<std::shared_ptr<Node>> edges;

	template <class Archive> void serialize(Archive& ar) {
		ar.defer(edges); // Not from inside this node: from serializeDeferments(), one node at a time
	}
};

ar.nvp("nodes", nodes);
ar.serializeDeferments();
```

Deferred values are stored without a name, in the order they were deferred; save and load have to call
`serializeDeferments()` at the same point. `ar.finish()` serializes the ones still pending.

## Archives

| Header | Archives | |
|---|---|---|
| `vide/archive/json.hpp` | `JSONOutputArchive`, `JSONInputArchive` | Human readable (RapidJSON) |
| `vide/archive/xml.hpp` | `XMLOutputArchive`, `XMLInputArchive` | Human readable (RapidXML) |
| `vide/archive/binary.hpp` | `BinaryOutputArchive`, `BinaryInputArchive` | Fastest and most compact; same endianness only |
| `vide/archive/portable_binary.hpp` | `PortableBinaryOutputArchive`, `PortableBinaryInputArchive` | Binary, big endian on every machine |
| `vide/archive/proxy_archive.hpp` | `ProxyArchive<CRTP, Ar>` | Base for [proxy archives](#proxy-archives) |
| `vide/archive/fwd.hpp` | All of the above | Forward declarations only |

`ar.finish()` completes an archive: it serializes the pending deferred values and ends the document, JSON closes
its root and XML writes the document it built in memory. Without it the destructor does that, but has to swallow
write errors. Text archives reject values after it until `ar.reset(stream)`, which starts over as if the archive
were newly constructed on `stream`, the same one or another, keeping its options and the memory it allocated:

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

An unfinished document is dropped by `ar.reset(stream)` as it is, so it also recovers an archive after an
exception. An input archive loads from the current position of the stream.

### Text archives

- Every value is a node: named after `ar.nvp()`, `value0`, `value1`, ... in its parent when unnamed. A minimal
  type is a bare value, a container (`ar.size_tag()`) a JSON array or an XML element with `size="dynamic"`
- Loading looks named values up in their node, so they may load in another order than they were saved or be
  skipped; an unnamed load takes the value after the previous one. Containers load as many elements as their
  node has children
- Floating point values are written in the shortest form that loads back exactly, `long double` included (a
  string in JSON). Numbers are formatted and parsed independently of the locale
- `char` and `char8_t` strings are text; other character types are numbers, so `std::wstring` and `std::u16string` are arrays
- Input archives parse the whole stream from its current position up front; it does not have to be seekable
- Malformed input, a value of the wrong type and an integer out of the range of its type throw `vide::Exception`
- XML cannot store the NUL character: saving a string that holds one throws. `char` `'\0'` is an empty element
- XML element names have no escaping, so `ar.nvp()` names have to be valid XML names: `"two words"` or `"1st"`
  throw on save

Options are aggregates, give the ones to change:

```cpp
vide::JSONOutputArchive json(os, {.indent_length = 2});
vide::XMLOutputArchive xml(os, {.indent = false, .type_attributes = true});
```

| `JSONOutputArchive::Options` | Default | |
|---|---|---|
| `max_decimal_places` | all | Digits after the decimal point of floating point values, cut off beyond |
| `indent_char` | `' '` | `' '`, `'\t'`, `'\n'` or `'\r'` |
| `indent_length` | `4` | Indent characters per level; `0` still puts every value on its own line |

| `XMLOutputArchive::Options` | Default | |
|---|---|---|
| `precision` | `0` | Significant digits of floating point values; `0` is the shortest exact form |
| `indent` | `true` | Indent the elements |
| `type_attributes` | `false` | A `type` attribute naming the C++ type of each object and string |
| `size_attributes` | `true` | The `size="dynamic"` attribute of containers |

### Binary archives

- Values are stored as their raw bytes, without names or a header; a container size is a `VIDE_SIZE_TYPE`
- The data is only as portable as its types: `long` is 4 bytes on Windows and 8 on Linux. Prefer fixed width
  types (`std::int64_t`, ...) in data that leaves the machine
- Input archives read from the current position of the stream up to its end, measured by seeking: the stream
  has to be seekable (a file or string stream, not a pipe). Several archives can follow each other in one stream
- Open file streams with `std::ios::binary`; the archives work on the stream buffer directly and ignore the
  state and formatting flags of the stream
- Truncated input, a failed write and a `bool` byte other than `0` and `1` throw `vide::Exception`

Portable binary stores every value big endian (network byte order), so little endian machines swap the bytes
on both save and load. Floating point has to be IEEE 754.

## Supported types

Arithmetic types, enums and C arrays work out of the box. Everything else needs its header; nothing
is pulled in implicitly.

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

A `vide::smart_ptr_traits` specialization (`vide/smart_ptr_traits.hpp`) is all a smart pointer needs: plain,
polymorphic and sealed pointees, and shared objects, work as for the std pointers. A pointer that owns an object
made by `new` adopts it:

```cpp
template <class T>
struct vide::smart_ptr_traits<my::intrusive_ptr<T>> {
	using element_type = T;
	static constexpr bool shared = true; // Saved once, every ref to it loads the same object
	static my::intrusive_ptr<T> adopt(T* element) { return my::intrusive_ptr<T>(element); }
};
```

A shared pointer with an owner of its own makes the object from a `vide::ObjectRecipe` (size, alignment, construct
and destroy), keeps it as `stored_type`, the same for every `T`, and shares it as a pointer to `T`; see
`vide/type/memory.hpp` for `std::shared_ptr`. The pointer itself is null when default constructed, converts to `bool`
and reaches its object through `operator*`. A shared object cannot be referenced again through another pointer
template.

## Validation and security

vide treats input data as untrusted:

- Allocations are bounded by the size of the input, so a forged size cannot exhaust memory
- Binary `bool` values other than `0` and `1` are rejected
- Shared pointers are checked against the type they were first loaded as, polymorphic or not
- Containers with unique keys reject duplicate keys
- Comparators, key equality and hash function objects can validate keys before insertion
- A `std::u8string` has to be valid UTF-8 in every archive, checked on both save and load; `std::string` holds any bytes,
  the `utf8` validator opts in to the same check
- Enums can declare their valid values, checked on both save and load
- Built-in validators check individual values, such as sizes, null pointers or empty containers
- User defined validators can enforce any further rule of the data model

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
| `utf8` | `var` is valid UTF-8; for contiguous ranges of single byte characters: `std::string`, `std::vector<char>`, ... |

Validators are available on every archive (`ar.notnull`) and in the `vide` namespace (`vide::notnull`).
They run before saving and after loading, a failure throws `vide::Exception`.

A custom validator is any callable taking the value that throws `vide::Exception` on failure:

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

A `validate(key)` member on the comparator of an ordered container, or on the key equality or hash of an unordered
one, checks every key before saving it and before inserting a loaded one. Map values are not checked.

```cpp
struct PortLess : std::less<int> {
	void validate(int port) const {
		if (port < 1 || port > 65535)
			throw vide::Exception("Port out of range");
	}
};

std::map<int, Service, PortLess> services; // A port 0 in the input throws before it enters the map

static_assert(vide::key_validator<PortLess, int>); // <vide/concept.hpp>: a typo in validate() would skip it silently
```

### Enum domains

An enum declares its valid values, checked on save and load, with an annotation:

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

An enum without a domain accepts its enumerators only, or any value if it has none
(`enum class Handle : std::uint32_t {};`). `VIDE_STRICT_ENUM_DOMAIN=1` requires a domain on every serialized enum,
`VIDE_RELAXED_ENUM_DOMAIN=1` makes enums without one unbounded.
Binary archives can bulk copy unbounded enums.

Including `vide/enum.hpp` is cheap.

## Proxy archives

A proxy wraps an archive and can intercept any type at any depth. Serializers see the proxy type, so
they can also read context from it.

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

Pointers to registered polymorphic types fall back to the underlying archive, pointers into sealed hierarchies
stay in the proxy. Deferred values fall back too: `serializeDeferments()` serializes them through the underlying
archive, so a proxy that has to see them intercepts `vide::DeferredData<T>` on both sides and serializes the value
in place. `finish()` and `reset(stream)` are called on the archive itself, proxies do not forward them. A proxy
can opt out of validation with
`static constexpr bool enforce_validation = false;`.

Besides values, `process_as` also sees the tags created by the archive API, so these can be intercepted too:

| Tag | Created by | Members |
|---|---|---|
| `vide::BaseClass<B>`, `vide::VirtualBaseClass<B>` | `ar.base_class<B>(this)`, `ar.virtual_base_class<B>(this)` | `base_ptr` |
| `vide::DeferredData<T>` | `ar.defer(value)` | `value` |
| `vide::SizeTag<S>` | `ar.size_tag(n)` | `size` |
| `vide::BinaryData<N>` | `ar.binary_data(data, n)` | `data` (`void*`), `size` in elements of `N` bytes |
| `vide::MapItem<K, V>` | map serializers, one per entry | `key`, `value` |

`T`, `S`, `K` and `V` are const or references as the direction needs: `SizeTag<size_type>` when saving,
`SizeTag<size_type&>` when loading. Custom archives handle the same tags: JSON turns a `SizeTag` into an array.

## Reflection

> [!NOTE]
> Reflection support is early and needs a compiler with C++26 static reflection.

```cpp
#include <vide/type/reflection.hpp>

struct [[=vide::reflect]] Settings {
	static constexpr std::uint32_t serialize_class_version = 1;

	[[=vide::notnull]] std::shared_ptr<Theme> theme;
	int fontSize = 12;
	std::string language;
};
```

Public bases are serialized first, as `ar.base_class<B>(this)` (`virtual_base_class` for virtual ones) would;
an empty base without a serializer is skipped, a non-public one is a compile error. Then every non-static data member
is serialized by name. Validators attach as annotations. The annotation is not inherited: a derived class opts in on
its own.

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

A `std::unique_ptr<Shape>` or `std::shared_ptr<Shape>` holding a `Circle` now round trips as a `Circle`.
The casts come from the class hierarchy: any public base works, serialized through `base_class` or not. A base the
object holds more than once (two non-virtual paths lead to it) cannot be restored to the right subobject; saving or
loading through a pointer to it throws.

Archives store the type under its qualified name, inline namespaces included (`shapes::v2::Circle`). Template
specializations, local types and types in unnamed namespaces have no such name and need one of their own:
`VIDE_REGISTER_TYPE_WITH_NAME("circle", Circle)`, which also keeps the data stable across renames. Register after the
archive headers: a type binds to the archives registered at that point. `VIDE_REGISTER_DYNAMIC_INIT` covers types
in shared libraries.

### Sealed hierarchies

A sealed hierarchy is a polymorphic class hierarchy that lists every type its pointers may hold. Because of that,
smart pointers to it serialize without registration and without a global registry.

```cpp
#include <vide/sealed.hpp>

struct Move;
struct Attack;

struct [[=vide::sealed{^^Move, ^^Attack}]] Command {
	virtual ~Command() = default;
};
```

- `std::unique_ptr<Command>`, `std::shared_ptr<Command>` or any [described](#custom-smart-pointers) custom smart
  pointer serializes with the object's dynamic type, in every archive including proxies
- A pointer to a class lower in the hierarchy works too, for example `std::unique_ptr<Move>`
- No `VIDE_REGISTER_TYPE`, no startup instances, and no lookup by type name at runtime. Dispatch is a compile-time
  loop over the list
- Including `vide/sealed.hpp` costs almost nothing, so it can go on the declaration. Only the code that serializes
  the pointers needs `vide/type/sealed.hpp`

The annotated class is the root of the hierarchy: one annotation per hierarchy, listing every type its pointers may
hold, nested ones included, and the root itself if objects of it are saved. A type is stored as its position in the
list, a `vide::sealed_id_t` with 1 for the first and 0 for a null pointer, so the list only grows at its end. Saving a
type outside the list throws; pointers to a class that is neither in the list nor above a type in it do not compile.

A removed type leaves `^^void` in its place: `vide::sealed{^^Move, ^^void, ^^Attack}` keeps `Attack` at 3, and
loading data saved at position 2 throws.

Shared pointers store an object once, under a ref as for any other type; null is ref 0. Registered pointers share these
refs: a `std::shared_ptr` to a registered base above `Command` may point to the same object.

## Minimal serialization

A minimal type is stored as one bare value: text archives write `"id": 5` instead of `"id": {"value0": 5}`.

```cpp
struct Id {
	std::int32_t value;

	template <class Archive> std::int32_t& serialize_minimal(Archive&) {
		return value;
	}
};
```

`save_minimal` / `load_minimal` pairs cover asymmetric cases. A `vide::serializer<T>` specialization opts in
with `static constexpr bool minimal = true;`:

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
> A minimal `serialize` must make **exactly one unnamed `ar(value)` call**. No node is opened for a minimal
> type, so a second value, or a named one, ends up in the enclosing object and corrupts its layout.

## Configuration

Define these before including vide, or project wide.

| Macro | Default | |
|---|---|---|
| `VIDE_SIZE_TYPE` | `std::uint32_t` | Type of stored container sizes |
| `VIDE_POLYMORPHIC_ID_TYPE` | `std::uint16_t` | Type of stored polymorphic ids |
| `VIDE_SEALED_ID_TYPE` | `std::uint8_t` | Type of stored sealed positions; bounds a sealed list to 255 types |
| `VIDE_STRICT_ENUM_DOMAIN` | `0` | Enums without a domain fail to compile, instead of accepting their enumerators |
| `VIDE_RELAXED_ENUM_DOMAIN` | `0` | Enums without a domain accept every value, instead of their enumerators |
| `VIDE_DIAGNOSTIC_COLORS` | `0` | Highlight type names in vide's compile errors with ANSI colors; logs without ANSI support show the escapes as text |
| `VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER` | `8` | Reservation budget as a multiple of the input size; beyond it containers grow element wise |
| `VIDE_XML_ROOT_TAG_NAME` | `"root"` | Root element of XML archives |
| `VIDE_CLASS_VERSION_TAG_NAME` | `"vide_class_version"` | Name of stored class versions in text archives |
| `VIDE_ARCHIVE_VERSION_TAG_NAME` | `"vide_archive_version"` | Name of the stored archive version in text archives |
| `VIDE_FUNCTION_NAME_*` | `serialize`, `save`, ... | Names of the member serialization functions |
| `VIDE_FORCE_INLINE` | always inline attribute | Applied to the archive plumbing, one stack frame less per value in debug builds; define it empty to turn it off |

CMake options, all on by default when vide is the top level project:
`VIDE_BUILD_TESTS`, `VIDE_BUILD_SANDBOX`, `VIDE_BUILD_DOC`, `VIDE_INSTALL`.

## Relation to cereal

vide started as a fork of [USCiLab/cereal](https://github.com/USCiLab/cereal). It keeps cereal's overall
model, and with it most of cereal's caveats, but it is **not compatible** with cereal: neither the API nor
the data format. The new name makes that explicit.

Compared to cereal, vide:

- fixes a number of security vulnerabilities in deserialization
- adds proxy archives, validators, enum domains and reflection
- has a single serialization entry point (`vide::serializer<T>`) and a dependent name archive API (`ar.nvp(...)`)
- compiles significantly faster
- targets modern C++ only

Relevant upstream fixes are ported by hand; synced with cereal up to `22a1b369` (2026-07-24).

## Migration guide

### From cereal

1. Rename: `cereal` namespace, `<cereal/...>` includes and `CEREAL_*` macros become `vide`, `<vide/...>` and `VIDE_*`.
   Type headers live in `type/`, the std ones with an `std_` prefix: `types/vector.hpp` -> `type/std_vector.hpp`.
2. Free `serialize` / `save` / `load` functions become `vide::serializer<T>` specializations.
3. `ar(a, b, c)` becomes `ar(a)(b)(c)`; `CEREAL_NVP(x)` and `cereal::make_nvp("x", x)` become `ar.nvp("x", x)`.
   `cereal::base_class<B>(this)` becomes `ar.template base_class<B>(this)`, `cereal::defer(x)` becomes `ar.defer(x)`.
4. `CEREAL_CLASS_VERSION(T, n)` becomes `static constexpr std::uint32_t serialize_class_version = n;`.
5. `load_and_construct` is gone; types are default constructed (`vide::access` can reach private constructors).
6. Data written by cereal cannot be read by vide.

### From vide 3.x

- `#include <vide/archives/json.hpp>` becomes `#include <vide/archive/json.hpp>`, the same for every archive header;
  `vide/types/` becomes `vide/type/`
- Free serialization functions become `vide::serializer<T>` specializations
- `VIDE_CLASS_VERSION` becomes `serialize_class_version`; versioned serializers without one no longer store a version, so their data has to be re-saved
- Code using polymorphic pointers or `VIDE_REGISTER_TYPE` includes `vide/type/polymorphic.hpp` explicitly
- `VIDE_REGISTER_TYPE_WITH_NAME(T, "name")` becomes `VIDE_REGISTER_TYPE_WITH_NAME("name", T)`; `VIDE_REGISTER_POLYMORPHIC_RELATION` is gone
- A custom smart pointer serializer becomes a [`vide::smart_ptr_traits`](#custom-smart-pointers) specialization
- Custom text archives provide public `setNextName`, `startNode` and `finishNode`
- `ar(vide::make_nvp("x", x))` and `ar(VIDE_NVP(x))` become `ar.nvp("x", x)`
- `ar(vide::base_class<B>(this))` becomes `ar.template base_class<B>(this)`, the same for `virtual_base_class`
- `ar(vide::defer(x))` becomes `ar.defer(x)`; `ar(vide::binary_data(p, n * sizeof(T)))` becomes `ar.binary_data(p, n)`
- Archives drop the `IgnoreNVP` flag, proxy archives the `ignores_nvp` trait; `is_binary_archive` replaces it
- `using serialize_enable_reflection = void;` becomes `[[=vide::reflect]]` on the class; reflected classes now serialize their bases too, which changes their data
- The portable binary archives take no options; their data is always big endian and has no leading byte order marker.
  Data saved big endian by 3.x loads after skipping its first byte (`stream.ignore(1)`), unless it holds C arrays;
  other data has to be re-saved
- `saveBinary(data, bytes)` and `loadBinary(data, bytes)` of the binary archives become `ar.binary_data(data, size)`
- JSON and XML options are aggregates: `JSONOutputArchive::Options(2, IndentChar::space, 2)` becomes
  `{.max_decimal_places = 2, .indent_length = 2}`, `Options::NoIndent()` becomes `{.indent_length = 0}`,
  `XMLOutputArchive::Options().indent(false).outputType(true)` becomes `{.indent = false, .type_attributes = true}`.
  XML `precision` now defaults to `0`, the shortest exact form; `sizeAttributes` is `size_attributes`
- `saveBinaryValue` and `loadBinaryValue` of the text archives are gone; store binary data as a string of your
  own encoding. Data they wrote is a base64 string, `vide/external/base64.hpp` decodes it
- Custom binary input archives rename `maximumBinaryReadSize()` to `unread_bytes()`
- `ar.template safe_to_reserve<T>(size)` becomes `ar.template claim_reserve_budget<T>(size)`
- Enum domain enumerators become annotations: `enum class E { a, b, serialize_end_value }` becomes
  `enum class E { a, b, count [[=vide::end_value]] }` or `enum class [[=vide::enumerators]] E { a, b }`, the same for
  `serialize_max_value` and `serialize_unbounded` (`[[=vide::unbounded]]` on the enum); the
  `serialize_enum_*` free functions become `vide::enum_domain_of<E>` specializations.
  `VIDE_STRICT_ENUM_VALUE_SET` becomes `VIDE_STRICT_ENUM_DOMAIN`
- The `ranged(v)` validator becomes `each(v)`
- Enums without a domain accept their enumerators only; annotate bit flag enums with `[[=vide::unbounded]]`, or
  define `VIDE_RELAXED_ENUM_DOMAIN=1` to accept every value as before

## Roadmap

- Detailed error reports with serialization stack and archive position, also for validation
- Visitor / foreach algorithms over serializable types
- Scoped versions: `ar.scope_version(...)`, a version for a part of the archive

## Release notes

### 4.0.0 (experimental)

- Breaking: `vide::serializer<T>` is the only serialization entry point; free `serialize`, `save`, `load` and `*_minimal` functions are no longer used. Member functions work as before
- Breaking: Remove `VIDE_CLASS_VERSION`; `serialize_class_version` on the type or on its `vide::serializer<T>` is the only class version
- Breaking: Versioned serializers without `serialize_class_version` no longer store a version, which changes their data
- Breaking: The archive headers move from `vide/archives/` to `vide/archive/`
- Breaking: The type headers move from `vide/types/` to `vide/type/`
- Breaking: `vide.hpp` and the archive headers no longer include `type/polymorphic.hpp`
- Breaking: Map serialization covers the std and boost map types only, not every type with a `mapped_type`
- Breaking: The `ranged(v)` validator is renamed to `each(v)`
- Breaking: Text archives provide public `setNextName`, `startNode` and `finishNode`; `nvp()` names values through `setNextName`
- Breaking: In text archives the name of a deferred value or of an already serialized virtual base no longer lands on the next unnamed value
- Breaking: Remove the `THREAD_SAFE` option
- Breaking: Every header requires static reflection (`-freflection`), not only `type/reflection.hpp`
- Breaking: Enum value sets are called enum domains; `VIDE_STRICT_ENUM_VALUE_SET` is renamed to `VIDE_STRICT_ENUM_DOMAIN`
- Breaking: Enum domains are annotations: `[[=vide::unbounded]]`, `[[=vide::end_value(N)]]` and `[[=vide::max_value(N)]]` on the enum or bare `[[=vide::end_value]]` / `[[=vide::max_value]]` on an enumerator replace the `serialize_unbounded`, `serialize_end_value` and `serialize_max_value` enumerators
- Breaking: Specializations of `vide::enum_domain_of` replace the `serialize_enum_unbounded`, `serialize_enum_end_value`, `serialize_enum_max_value` and `serialize_enum_verify` free functions; `vide::valid_if(predicate)` replaces `serialize_enum_verify`
- Breaking: An enum without a domain accepts its enumerators only, or any value if it has none; `VIDE_RELAXED_ENUM_DOMAIN` accepts any value as before
- Breaking: Remove `vide::NameValuePair`, `vide::make_nvp`, `VIDE_NVP` and `vide/nvp.hpp`; `ar.nvp("name", value)` names values
- Breaking: Remove the `IgnoreNVP` archive flag and the `ignores_nvp` archive trait
- Breaking: Remove `vide::defer`, `vide::binary_data`, `vide::make_size_tag` and `vide::make_map_item`; `ar.defer(value)` and `ar.binary_data(data, size)` replace the first two
- Breaking: Rename `vide::base_class` and `vide::virtual_base_class` to `vide::BaseClass` and `vide::VirtualBaseClass`; `ar.base_class<B>(this)` and `ar.virtual_base_class<B>(this)` are unchanged
- Breaking: `vide::BinaryData` is templated on the element size instead of the pointer type and holds an element count instead of a byte count
- Breaking: `[[=vide::reflect]]` on the class replaces `using serialize_enable_reflection = void` for reflection based serialization, and derived classes no longer inherit it
- Breaking: `vide::util::type_name<T>` replaces `vide::util::demangledName<T>()`
- Breaking: Remove `VIDE_REGISTER_POLYMORPHIC_RELATION`; a registered type converts to its public bases without `base_class` calls or relations
- Breaking: Custom smart pointers specialize `vide::smart_ptr_traits` instead of providing their own serializers, for polymorphic and non-polymorphic pointees alike, and load registered polymorphic types whatever their owner; `vide::SmartPtrTag`, `vide::detail::PolymorphicCasters` and `getBindingMapOutput` are removed
- Breaking: `VIDE_REGISTER_TYPE` stores the qualified name of the type instead of the macro argument as written, which changes the data of types registered through an alias, without full qualification or inside an inline namespace
- Breaking: Template specializations, local types and types in unnamed namespaces need `VIDE_REGISTER_TYPE_WITH_NAME`
- Breaking: `VIDE_REGISTER_TYPE_WITH_NAME(Name, Type)` takes the name first, so the type may contain commas
- Breaking: `VIDE_REGISTER_TYPE` is a compile error for a type without virtual functions, before any archive is registered, or when no registered archive can serialize the type; it used to fail when saving or loading
- Breaking: Loading a `std::unique_ptr<T, D>` with a deleter other than `std::default_delete<T>` is a compile error; the object came from `new` and was released through `D`
- Breaking fix: Reflection based serialization includes public base classes, which changes the data of reflected classes with bases; a non-public base is a compile error
- Breaking fix: Saving or loading a polymorphic pointer through a base the object holds more than once throws; loading bound it to the first such base, whichever one was saved
- Breaking fix: Portable binary keeps the element order of C arrays saved in the non-native byte order; v3 stored them reversed, so such data loads reversed
- Breaking: Portable binary always stores big endian (network byte order) and drops the leading byte order marker, which changes its data
- Breaking: Remove the `Options` of the portable binary archives
- Breaking: Remove `saveBinary` and `loadBinary` from the binary archives; `ar.binary_data(data, size)` replaces them
- Breaking: Rename `maximumBinaryReadSize()` of the binary input archives to `unread_bytes()`
- Breaking: The options of `JSONOutputArchive` and `XMLOutputArchive` are aggregates for designated initializers; `JSONOutputArchive::Options::NoIndent()`, `IndentChar` and the XML option setters are removed
- Breaking: XML writes floating point values in their shortest exact form instead of 17 significant digits, which changes its data; the data of earlier versions still loads
- Breaking: Remove `saveBinaryValue` and `loadBinaryValue` from the JSON and XML archives
- Breaking: Remove `std::nullptr_t` support from the JSON and XML archives, no other archive had it
- Breaking: XML archives throw on saving a name that is not a valid XML name (`"1st"`, `"two words"`) instead of writing an invalid document; a name with whitespace did not even load back
- Breaking: Text archive internals (`saveValue`, `loadValue`, `writeName`, `makeArray`, `loadSize`, `getNodeName`, ...) are private; custom proxies and archives use the archive API
- Breaking: Rename the `vide::arithmetic` concept to `vide::Arithmetic`
- Breaking: Rename `ar.safe_to_reserve<T>()` to `ar.claim_reserve_budget<T>()`: it spends the budget it returns
- Breaking: `std::stack`, `std::queue` and a `std::priority_queue` with an empty comparator (`std::less`, ...) store their underlying container without a node of their own, which changes their JSON and XML data
- Breaking: `std::u8string` is text in JSON and XML instead of an array of numbers, which changes its JSON and XML data
- Add: Saving or loading a `std::u8string` that is not valid UTF-8 throws, in every archive
- Add: `utf8` validator for `std::string` and other ranges of single byte characters
- Add: Key validation: a `validate(key)` member on the comparator, key equality or hash of a set or map checks its keys on save and before inserting them on load; `vide::key_validator` checks that a function object qualifies
- Breaking: `type/std_queue.hpp` no longer includes `type/functional.hpp`
- Add: `ar.defer(value)` and `ar.binary_data(data, size)`
- Add: Opt-in archive version: `ar.archive_version(n)` stores one version for the whole archive, `ar.archive_version()` reads it in any serializer
- Add: `ar.finish()` completes an archive and throws on errors the destructor has to swallow
- Add: `ar.reset(stream)` starts an archive over on the same or another stream, reusing its memory for the next document
- Add: Sealed hierarchies: `[[=vide::sealed{^^Move, ^^Attack}]]` on a polymorphic class lists the types its pointers may hold, which then serialize without registration, stored by position, through proxy archives too
- Add: `VIDE_SEALED_ID_TYPE`, defaults to `std::uint8_t`
- Improve: A smart pointer to a polymorphic or sealed type names the missing `vide/type/polymorphic.hpp` or `vide/type/sealed.hpp` in its compile error
- Add: `[[=vide::enumerators]]` enum domain, the declared enumerators only
- Add: `vide/enum.hpp` declares the enum domains alone, cheap to include next to an annotated enum
- Improve: Proxy archives can intercept container sizes (`vide::SizeTag`)
- Add: `static constexpr bool minimal = true` for `vide::serializer<T>` specializations
- Add: boost `flat_multiset` serializer
- Add: `std::flat_map`, `std::flat_multimap`, `std::flat_set` and `std::flat_multiset` serializers
- Add: `std::inplace_vector` serializer; loading more elements than its capacity throws
- Add: `std::expected` serializer, `std::expected<void, E>` included
- Add: `std::unexpected` serializer, stored as its bare error
- Add: `std::filesystem::path` serializer, stored as its generic format UTF-8 string; a path that is not valid UTF-8 throws
- Add: `std::equal_to`, `std::not_equal_to`, `std::compare_three_way`, `std::ranges` comparison and `std::hash` serializers; they store nothing
- Add: Reflection based serialization of bit-fields; a loaded value too wide for its bit-field throws
- Add: `VIDE_FORCE_INLINE`, always inlining the archive plumbing in debug builds too; define it empty to turn it off
- Add: `vide/archive/fwd.hpp` with forward declarations of every archive
- Improve: Faster compilation of serializer lookup and polymorphic registration
- Improve: Shallower call stacks, easier to step through in a debugger
- Improve: Faster portable binary on little endian machines
- Improve: A missing serializer or an incomplete type is a single compile error that names the type and the archive
- Improve: Serializing an enum known only from an opaque declaration (`enum class E;`) is a compile error instead of skipping its domain validation
- Improve: Serializing a `std::unique_ptr<T[]>` is a compile error that names the type
- Improve: Loading a `std::bitset` throws on data with a set bit past its size or a bit string of another length
- Improve: The load errors of `std::bitset` and `std::variant` name the sizes involved: the bitset size, the bit string length, the stored index and the alternative count
- Improve: Loading a boost `flat_set` or `flat_multiset` reserves its memory up front
- Improve: Compile errors name the types involved for clashing member serializers, clashing or (strict mode) missing enum domains, raw pointers and smart pointers over `VIDE_SMART_PTR_MAX_SIZE`
- Add: `VIDE_DIAGNOSTIC_COLORS=1` colors the type names in compile errors
- Improve: Exception messages name types without their default template arguments: `std::vector<int>` instead of `std::vector<int, std::allocator<int> >`
- Fix: `ar.each()` is available on output archives
- Fix: `each(v)`, `indirect(v)` and `indirect_maxsize(n)` compile as reflection annotations
- Fix: `notnull` on a `std::optional` checks the optional, not its value
- Add: Saving or loading a polymorphic type throws when another type is registered under the same name
- Fix: A shared pointer load that threw (unknown polymorphic type name, ...) failed an assertion in debug builds
- Fix: A polymorphic smart pointer keeps its previous value when loading it throws
- Fix: Objects loaded through a `std::shared_ptr` to a polymorphic base connect their `enable_shared_from_this`
- Improve: A loaded `std::shared_ptr` object shares one allocation with its control block
- Fix: Loading a `std::list` past the reserve budget appended to the elements it held instead of replacing them
- Fix: Archives with `enforce_validation = false` still ran the validators passed to `ar(value, ...)` and `ar.nvp(...)`
- Fix: A `std::bitset` saved by a text archive where `unsigned long` is 64 bits wide failed to load where it is 32 bits wide
- Fix: A shared pointer save that threw failed an assertion in debug builds
- Fix: Saving a container with more elements than `VIDE_SIZE_TYPE` holds throws instead of storing a truncated size
- Fix: Loading a `std::vector<bool>` reserved only an eighth of the memory it needs up front
- Fix: With a 64 bit `VIDE_SIZE_TYPE`, or in 32 bit builds, a forged container size could get past the allocation bounds
- Fix: `std::forward_list` did not compile with a 64 bit `VIDE_SIZE_TYPE`
- Fix: Possible hash collision between registered class versions
- Fix: `long long` and `unsigned long long` JSON deserialization on Linux
- Fix: The XML input archive crashed on input with fewer elements than the loaded types expect; it throws instead
- Fix: Text archives silently truncated an integer outside the range of its type (`300` loaded into an `std::int8_t` as `44`); it throws instead
- Fix: The XML input archive accepted trailing characters after a number (`12abc` as `12`) and loaded an invalid bool as `false`; both throw
- Fix: JSON reports parse errors with their offset; malformed input and values of the wrong type threw RapidJSON assertion failures or were not detected
- Fix: JSON strings with a NUL character loaded cut at it; XML throws on saving them instead of cutting them
- Fix: XML stored `long double` with double precision
- Fix: XML number formatting depended on the global locale
- Fix: `std::wstring`, `std::u16string`, `std::u32string`, `wchar_t`, `char8_t`, `char16_t` and `char32_t` did not compile with the XML archives, wide strings neither with JSON
- Fix: An empty JSON output archive wrote nothing instead of `{}`
- Fix: In JSON the name given to an array element landed on the next unnamed value after the array
- Fix: A second `serializeDeferments()` serialized the values deferred before the first one again
- Improve: An XML output archive left by an exception writes nothing instead of an incomplete document that loads
- Improve: The JSON input archive reads from unseekable streams, and parses iteratively, so deeply nested input cannot overflow the stack
- Improve: Text archives write through the stream buffer, without a sentry per character; a failed JSON write throws
- Fix: Linux build
- Fix: Proxy archives preferring their forwarding `process_as` over a derived proxy's overload for a const type
- Fix: `type/std_queue.hpp` missing the serializer of `std::priority_queue`'s default container
- Fix: Reflection based serialization dropping validator annotations constrained to the member type, like one that accepts ranges only
- Build: `CMAKE_COLOR_DIAGNOSTICS` replaces `VIDE_FORCE_COLORED_OUTPUT`, `CMAKE_LINKER_TYPE` replaces `VIDE_ALTERNATIVE_LINKER`
- Build: `VIDE_SKIP_PERFORMANCE_COMPARISON` becomes the opt-in `VIDE_BUILD_PERFORMANCE_COMPARISON`; new opt-in `VIDE_BUILD_PORTABILITY_TEST`
- Build: Package files install to `share/cmake/vide`; the default build type is only set when vide is the top level project
- Build: New `VIDE_COVERAGE` option; the `update-doc` target is removed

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

vide is licensed under the [BSD 3-Clause license](LICENSE). Bundled third-party code keeps its own license
(see `include/vide/external`).
