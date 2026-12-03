#pragma once

#include <vide/archive/fwd.hpp>
#include <vide/concept.hpp>
#include <vide/details/text_value.hpp>
#include <vide/details/throw.hpp>
#include <vide/details/utf8.hpp>
#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/size_tag.hpp>
#include <vide/vide.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <iterator>
#include <limits>
#include <ostream>
#include <streambuf>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>


namespace vide { // --------------------------------------------------------------------------------

/// Thrown by a failed internal assertion of RapidJSON: a misused archive. Malformed input throws vide::Exception
struct RapidJSONException : Exception {
	using Exception::Exception;
};

namespace detail {

template <class = void>
[[noreturn]] VIDE_NOINLINE void throw_rapidjson_assertion(const char* condition) {
	throw RapidJSONException(std::string("rapidjson internal assertion failure: ") + condition);
}

} // namespace detail

} // namespace vide --------------------------------------------------------------------------------

// RapidJSON reads its configuration before its first include
#ifndef VIDE_RAPIDJSON_ASSERT_THROWS
#define VIDE_RAPIDJSON_ASSERT_THROWS
#endif

#ifndef VIDE_RAPIDJSON_ASSERT
#define VIDE_RAPIDJSON_ASSERT(x) ((x) ? static_cast<void>(0) : ::vide::detail::throw_rapidjson_assertion(#x))
#endif

#include <vide/external/rapidjson/document.h>
#include <vide/external/rapidjson/error/en.h>
#include <vide/external/rapidjson/prettywriter.h>


namespace vide::detail { // -----------------------------------------------------------------------

/// RapidJSON output stream straight into the stream buffer, like the binary archives: no sentry per character,
/// the state and formatting flags of the stream are bypassed
class JSONWriteStream {
	std::streambuf* buffer;

public:
	using Ch = char;

	explicit JSONWriteStream(std::ostream& stream) :
		buffer(stream.rdbuf()) {}

	void Put(char c) {
		using traits = std::streambuf::traits_type;
		if (traits::eq_int_type(buffer->sputc(c), traits::eof()))
			throw_exception("Failed to write to the JSON output stream.");
	}

	void Flush() {}
};

/// Wider than double, so stored as a string: long double, std::float128_t. Same on every platform on purpose,
/// long double is a string even where it is a double
template <class T>
constexpr inline bool json_number_as_string = std::is_same_v<T, long double> ||
		(std::is_floating_point_v<T> && std::numeric_limits<T>::digits > std::numeric_limits<double>::digits);

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

/// Saves values as a JSON document. Named values become members of the object of their node, unnamed ones are
/// named "value0", "value1", ... in it; ar.size_tag() makes the node an array instead. Output is written as it
/// goes, the root closes at finish() or on destruction
class JSONOutputArchive : public OutputArchive<JSONOutputArchive, TextArchive> {
	using Writer = VIDE_RAPIDJSON_NAMESPACE::PrettyWriter<detail::JSONWriteStream, VIDE_RAPIDJSON_NAMESPACE::UTF8<>,
			VIDE_RAPIDJSON_NAMESPACE::UTF8<>, VIDE_RAPIDJSON_NAMESPACE::CrtAllocator, VIDE_RAPIDJSON_NAMESPACE::kWriteNanAndInfFlag>;

public:
	struct Options {
		/// Digits after the decimal point of floating point values, cut off past it. The default keeps every digit:
		/// the shortest text that loads back exactly
		int max_decimal_places = Writer::kDefaultMaxDecimalPlaces;
		/// `' '`, `'\t'`, `'\n'` or `'\r'`
		char indent_char = ' ';
		/// Repeats of indent_char per level; 0 still puts every value on a line of its own
		unsigned indent_length = 4;
	};

private:
	/// Node being written. Opened at its first value, empty ones on finish: by then object or array is known
	struct Node {
		bool array = false;
		bool opened = false;
		std::uint32_t unnamedCount = 0;
	};

	detail::JSONWriteStream output;
	Writer writer;
	/// Name of the next value, nullptr for an unnamed one
	const char* nextName = nullptr;
	/// The root first
	std::vector<Node> nodes;

public:
	explicit JSONOutputArchive(std::ostream& stream) :
		JSONOutputArchive(stream, Options{}) {}

	explicit JSONOutputArchive(std::ostream& stream, const Options& options) :
		output(stream),
		writer(output) {
		writer.SetMaxDecimalPlaces(options.max_decimal_places);
		writer.SetIndent(options.indent_char, options.indent_length);
		nodes.emplace_back();
	}

	/// Closes the root unless finish() did. An exception that left nodes open leaves the output unclosed, so it
	/// does not load
	~JSONOutputArchive() noexcept {
		if (nodes.size() != 1)
			return;

		try {
			closeRoot();
		} catch (...) {
			// A failed write cannot be reported from a destructor
		}
	}

	/// Completes the archive: serializes the pending deferments and closes the root, which the destructor does
	/// otherwise, swallowing its errors. Values after it throw until reset()
	void finish() {
		OutputArchive::finish();
		closeRoot();
	}

	/// Starts over on stream as if newly constructed on it, keeping the options and the allocated memory. An
	/// unfinished document is dropped as it is, nothing more is written for it
	void reset(std::ostream& stream) {
		resetState();
		output = detail::JSONWriteStream(stream);
		writer.Reset(output);
		nextName = nullptr;
		nodes.clear();
		nodes.emplace_back();
	}

public:
	void setNextName(const char* name) {
		nextName = name;
	}

	/// Opens a node for the next value, an object until ar.size_tag() makes it an array
	void startNode() {
		beginValue();
		nodes.emplace_back();
	}

	void finishNode() {
		closeNode();
		nextName = nullptr;
	}

private:
	/// Nothing left to do once closed
	void closeRoot() {
		if (nodes.empty())
			return;
		if (nodes.size() != 1)
			detail::throw_exception("JSON archives cannot finish inside a value: an object or array is still open.");
		closeNode();
	}

	/// Node of the next value; none once finished
	Node& currentNode() {
		if (nodes.empty()) [[unlikely]]
			detail::throw_exception("JSON archive is finished, reset it before the next value.");
		return nodes.back();
	}

	/// Opens the current node at its first value and writes the key of the value: the next name or "valueN".
	/// Array elements are unnamed, a name given to one is dropped
	void beginValue() {
		Node& node = currentNode();
		if (!node.opened) {
			node.opened = true;
			if (node.array)
				writer.StartArray();
			else
				writer.StartObject();
		}

		const char* const name = std::exchange(nextName, nullptr);
		if (node.array)
			return;

		if (name != nullptr) {
			writer.Key(name);
		} else {
			const auto key = detail::unnamed_name(node.unnamedCount++);
			writer.Key(key.chars.data(), static_cast<VIDE_RAPIDJSON_NAMESPACE::SizeType>(key.size));
		}
	}

	void closeNode() {
		const Node& node = nodes.back();
		if (node.array) {
			if (!node.opened)
				writer.StartArray();
			writer.EndArray();
		} else {
			if (!node.opened)
				writer.StartObject();
			writer.EndObject();
		}
		nodes.pop_back();
	}

	void writeString(std::string_view text) {
		writer.String(text.data(), detail::checked_size<VIDE_RAPIDJSON_NAMESPACE::SizeType>(text.size()));
	}

	template <class T>
	void writeValue(T value) {
		if constexpr (std::is_same_v<T, bool>) {
			writer.Bool(value);
		} else if constexpr (detail::json_number_as_string<T>) {
			writeString(detail::to_text(value).view());
		} else if constexpr (std::is_floating_point_v<T>) {
			writer.Double(static_cast<double>(value));
		} else if constexpr (std::is_signed_v<T>) {
			if constexpr (sizeof(T) <= sizeof(std::int32_t))
				writer.Int(static_cast<std::int32_t>(value));
			else
				writer.Int64(static_cast<std::int64_t>(value));
		} else {
			if constexpr (sizeof(T) <= sizeof(std::uint32_t))
				writer.Uint(static_cast<std::uint32_t>(value));
			else
				writer.Uint64(static_cast<std::uint64_t>(value));
		}
	}

public:
	using OutputArchive::process_as;

	// No stored size: the node becomes an array, its length is the size
	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As&, const SizeTag<Size>&) {
		Node& node = currentNode();
		if (node.opened && !node.array)
			detail::throw_exception("JSON archives need ar.size_tag() before any other value of its node.");
		node.array = true;
	}

	template <class As, Arithmetic T>
	VIDE_FORCE_INLINE void process_as(As&, const T& value) {
		beginValue();
		writeValue(value);
	}

	// char and char8_t strings are text; other character types are containers of numbers: wchar_t has no
	// encoding to convert from
	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, const std::basic_string<char, Traits, Alloc>& value) {
		beginValue();
		writeString(value);
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, const std::basic_string<char8_t, Traits, Alloc>& value) {
		const std::string_view text(reinterpret_cast<const char*>(value.data()), value.size());
		if (const auto valid = detail::valid_utf8_length(text); valid != text.size())
			detail::throw_invalid_utf8("JSON archives cannot store a std::u8string that is not valid UTF-8.", valid);

		beginValue();
		writeString(text);
	}
};

// -------------------------------------------------------------------------------------------------

/// Loads the data of JSONOutputArchive. Parses all of the stream from its current position up front, and again at
/// reset(); the input size bounds the memory reserved for containers (VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER).
/// A named load takes the member of that name from anywhere in its object, an unnamed one the member after the
/// previous load, so loading may follow another order than saving:
///
///     ar.nvp("value1", value1); // In order
///     ar.nvp("value3", value3); // Not next: looked up, value2 is skipped
///     ar(value4);               // Unnamed: continues after value3
///
/// A container loads as many elements as its node has children, so hand edited arrays stay loadable
class JSONInputArchive : public InputArchive<JSONInputArchive, TextArchive> {
	using Value = VIDE_RAPIDJSON_NAMESPACE::Value;

	/// NaN and Infinity as saved; iterative on purpose, deeply nested input cannot overflow the stack of the parser
	static constexpr unsigned parse_flags = VIDE_RAPIDJSON_NAMESPACE::kParseFullPrecisionFlag |
			VIDE_RAPIDJSON_NAMESPACE::kParseNanAndInfFlag | VIDE_RAPIDJSON_NAMESPACE::kParseIterativeFlag;

	/// Object or array being read
	struct Node {
		const Value* value;
		/// Index of the next child to load
		std::size_t next = 0;
	};

	/// Input of the last parse; a member only to keep its capacity for reset()
	std::vector<char> text;
	VIDE_RAPIDJSON_NAMESPACE::Document document;
	/// Name of the next value, nullptr for an unnamed one
	const char* nextName = nullptr;
	/// The root first
	std::vector<Node> nodes;

public:
	explicit JSONInputArchive(std::istream& stream) {
		parse(stream);
	}

	/// Starts over on stream as if newly constructed on it, reusing the allocated memory: loads from its current
	/// position. Throws on invalid input, which leaves nothing to load
	void reset(std::istream& stream) {
		resetState();
		parse(stream);
	}

public:
	void setNextName(const char* name) {
		nextName = name;
	}

	/// Enters the next value, which has to be an object or an array
	void startNode() {
		const Value& value = takeNext();
		if (!value.IsObject() && !value.IsArray())
			throwMismatch("object or array", value);
		nodes.push_back({&value});
	}

	void finishNode() {
		nodes.pop_back();
		nextName = nullptr;
	}

private:
	/// Parses the rest of stream and enters its root
	void parse(std::istream& stream) {
		nextName = nullptr;
		nodes.clear();
		// The root until the input proves valid: a failed reset() leaves nothing to load, not a broken document
		static const Value emptyRoot(VIDE_RAPIDJSON_NAMESPACE::kObjectType);
		nodes.push_back({&emptyRoot});

		text.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
		reserveMemoryBudget = text.size() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER;

		// The values of the previous parse live in the pool: dropped before the pool releases them
		document.SetNull();
		document.GetAllocator().Clear();
		document.Parse<parse_flags>(text.data(), text.size());
		if (document.HasParseError())
			throw Exception("JSON parse error at offset " + std::to_string(document.GetErrorOffset()) + ": " +
					VIDE_RAPIDJSON_NAMESPACE::GetParseError_En(document.GetParseError()));
		if (!document.IsObject() && !document.IsArray())
			throw Exception("JSON root is " + kindOf(document) + ", not an object or an array.");

		nodes.back().value = &document;
	}

	[[nodiscard]] static std::string kindOf(const Value& value) {
		switch (value.GetType()) {
		case VIDE_RAPIDJSON_NAMESPACE::kNullType: return "null";
		case VIDE_RAPIDJSON_NAMESPACE::kFalseType: [[fallthrough]];
		case VIDE_RAPIDJSON_NAMESPACE::kTrueType: return "a bool";
		case VIDE_RAPIDJSON_NAMESPACE::kObjectType: return "an object";
		case VIDE_RAPIDJSON_NAMESPACE::kArrayType: return "an array";
		case VIDE_RAPIDJSON_NAMESPACE::kStringType: return "a string";
		case VIDE_RAPIDJSON_NAMESPACE::kNumberType: return "a number";
		}
		return "unknown";
	}

	[[noreturn]] VIDE_NOINLINE static void throwMismatch(std::string_view expected, const Value& found) {
		throw Exception("Expected JSON " + std::string(expected) + ", found " + kindOf(found) + ".");
	}

	[[nodiscard]] static std::size_t childCount(const Value& value) {
		return value.IsArray() ? value.Size() : value.MemberCount();
	}

	[[nodiscard]] static std::string_view memberName(const Value& object, std::size_t index) {
		const auto& name = object.MemberBegin()[static_cast<std::ptrdiff_t>(index)].name;
		return {name.GetString(), name.GetStringLength()};
	}

	/// Index of the member named name; throws when there is none
	[[nodiscard]] static std::size_t findMember(const Value& object, std::string_view name) {
		for (std::size_t index = 0; index < object.MemberCount(); ++index)
			if (memberName(object, index) == name)
				return index;

		throw Exception("JSON object has no member named \"" + std::string(name) + "\".");
	}

	/// The next child of the current node, or the member named nextName. Array elements are unnamed, a name given
	/// to one is ignored
	const Value& takeNext() {
		Node& node = nodes.back();
		const Value& container = *node.value;
		const char* const name = std::exchange(nextName, nullptr);

		if (container.IsObject() && name != nullptr)
			if (node.next >= container.MemberCount() || memberName(container, node.next) != name)
				node.next = findMember(container, name);

		if (node.next >= childCount(container))
			throw Exception("JSON " + std::string(container.IsArray() ? "array" : "object") + " has no more values to load.");

		const auto index = node.next++;
		if (container.IsArray())
			return container[static_cast<VIDE_RAPIDJSON_NAMESPACE::SizeType>(index)];
		return container.MemberBegin()[static_cast<std::ptrdiff_t>(index)].value;
	}

	template <class T>
	static void readValue(const Value& source, T& value) {
		if constexpr (std::is_same_v<T, bool>) {
			if (!source.IsBool())
				throwMismatch("bool", source);
			value = source.GetBool();

		} else if constexpr (detail::json_number_as_string<T>) {
			if (!source.IsString())
				throwMismatch("string", source);
			const std::string_view text(source.GetString(), source.GetStringLength());
			if (detail::from_text(text, value) != std::errc{})
				throwInvalidText(text, util::type_name<T>);

		} else if constexpr (std::is_floating_point_v<T>) {
			if (!source.IsNumber())
				throwMismatch("number", source);
			value = static_cast<T>(source.GetDouble());

		} else {
			// Read at full width, then checked: a narrower Get would wrap 300 into a signed char as 44
			using Integer = detail::text_integer_t<T>;

			if (source.IsUint64()) {
				const auto number = source.GetUint64();
				if (!std::in_range<Integer>(number))
					throwOutOfRange(number, util::type_name<T>);
				value = static_cast<T>(number);
			} else if (source.IsInt64()) {
				const auto number = source.GetInt64();
				if (!std::in_range<Integer>(number))
					throwOutOfRange(number, util::type_name<T>);
				value = static_cast<T>(number);
			} else {
				throwMismatch("integer", source);
			}
		}
	}

	[[noreturn]] VIDE_NOINLINE static void throwInvalidText(std::string_view text, std::string_view typeName) {
		throw Exception("JSON string " + detail::quoted_excerpt(text) + " is not a valid " + std::string(typeName) + ".");
	}

	/// Number is the std::uint64_t or std::int64_t read: two instances serve every integer type
	template <class Number>
	[[noreturn]] VIDE_NOINLINE static void throwOutOfRange(Number number, std::string_view typeName) {
		throw Exception("JSON integer " + std::to_string(number) + " is out of the range of " + std::string(typeName) + ".");
	}

public:
	using InputArchive::process_as;

	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As&, SizeTag<Size>& tag) {
		tag.size = detail::checked_size<size_type>(childCount(*nodes.back().value));
	}

	template <class As, Arithmetic T>
	VIDE_FORCE_INLINE void process_as(As&, T& value) {
		readValue(takeNext(), value);
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, std::basic_string<char, Traits, Alloc>& value) {
		const Value& source = takeNext();
		if (!source.IsString())
			throwMismatch("string", source);
		value.assign(source.GetString(), source.GetStringLength());
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, std::basic_string<char8_t, Traits, Alloc>& value) {
		const Value& source = takeNext();
		if (!source.IsString())
			throwMismatch("string", source);

		// No validation by the parser: raw bytes pass it as they are
		const std::string_view text(source.GetString(), source.GetStringLength());
		if (const auto valid = detail::valid_utf8_length(text); valid != text.size())
			detail::throw_invalid_utf8("JSON string is not valid UTF-8.", valid);

		// A byte copy on purpose: char8_t may not alias the char buffer of the parser, memcpy does not alias
		value.resize_and_overwrite(text.size(), [&](char8_t* data, auto size) {
			std::memcpy(data, text.data(), size);
			return size;
		});
	}
};

} // namespace vide --------------------------------------------------------------------------------

// Polymorphic support
VIDE_REGISTER_ARCHIVE(vide::JSONOutputArchive)
VIDE_REGISTER_ARCHIVE(vide::JSONInputArchive)
