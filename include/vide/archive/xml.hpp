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

#include <vide/external/rapidxml/rapidxml.hpp>
#include <vide/external/rapidxml/rapidxml_print.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <iterator>
#include <ostream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>


namespace vide::detail { // -----------------------------------------------------------------------

/// Whitespace the parser trims from the ends of element text, unless the element has xml:space="preserve"
[[nodiscard]] constexpr bool is_xml_whitespace(char c) {
	return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

/// True for a valid XML element name: "two words" and "1st" are not. Bytes past ASCII pass unchecked, the
/// parts of UTF-8 encoded letters
[[nodiscard]] constexpr bool is_xml_name(std::string_view name) {
	const auto starts = [](unsigned char c) {
		return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == ':' || c >= 0x80;
	};
	const auto continues = [&](unsigned char c) {
		return starts(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
	};
	return !name.empty() && starts(static_cast<unsigned char>(name.front())) &&
			std::ranges::all_of(name.substr(1), [&](char c) { return continues(static_cast<unsigned char>(c)); });
}

[[nodiscard]] inline std::string_view xml_name(const rapidxml::xml_node<>& node) {
	return {node.name(), node.name_size()};
}

/// Up to the terminator on purpose: value_size() is stale after entity expansion under xml:space="preserve"
[[nodiscard]] inline std::string_view xml_text(const rapidxml::xml_node<>& node) {
	return node.value();
}

} // namespace vide::detail ------------------------------------------------------------------------

namespace vide { // --------------------------------------------------------------------------------

/// Saves values as an XML document under a VIDE_XML_ROOT_TAG_NAME element. Every value is an element: named
/// after its name, or "value0", "value1", ... in its parent when unnamed. The document is built in memory and
/// written at finish() or on destruction
class XMLOutputArchive : public OutputArchive<XMLOutputArchive, TextArchive> {
public:
	struct Options {
		/// Significant digits of floating point values; 0 writes the shortest text that loads back exactly
		int precision = 0;
		bool indent = true;
		/// type="..." on every element of an object or a string: its C++ type, as the platform spells it
		bool type_attributes = false;
		/// size="dynamic" on the element of a container (ar.size_tag())
		bool size_attributes = true;
	};

	static constexpr bool inserts_type_attribute = true;

private:
	using Element = rapidxml::xml_node<>;

	/// Element being written
	struct Node {
		Element* element;
		std::uint32_t unnamedCount = 0;
	};

	std::ostream* stream;
	Options options;
	rapidxml::xml_document<> document;
	/// Name of the next value, nullptr for an unnamed one
	const char* nextName = nullptr;
	/// The root first
	std::vector<Node> nodes;

public:
	explicit XMLOutputArchive(std::ostream& stream) :
		XMLOutputArchive(stream, Options{}) {}

	explicit XMLOutputArchive(std::ostream& stream, const Options& options) :
		stream(&stream),
		options(options) {
		createDocument();
	}

	/// Writes the document unless finish() did. An exception that left elements open writes nothing: an incomplete
	/// document would load
	~XMLOutputArchive() noexcept {
		if (nodes.size() != 1)
			return;

		try {
			writeDocument();
		} catch (...) {
			// A failed write cannot be reported from a destructor
		}
	}

	/// Completes the archive: serializes the pending deferments and writes the document, which the destructor
	/// does otherwise, swallowing its errors. Values after it throw until reset()
	void finish() {
		OutputArchive::finish();
		writeDocument();
	}

	/// Starts over on stream as if newly constructed on it, keeping the options and the allocated memory. An
	/// unfinished document is dropped, nothing is written for it
	void reset(std::ostream& stream) {
		resetState();
		this->stream = &stream;
		createDocument();
	}

public:
	void setNextName(const char* name) {
		nextName = name;
	}

	/// Opens a child element for the next value
	void startNode() {
		Node& parent = currentNode();
		const char* const name = std::exchange(nextName, nullptr);
		const auto unnamed = name == nullptr ? detail::unnamed_name(parent.unnamedCount++) : detail::ShortText<16>{};
		const std::string_view elementName = name == nullptr ? unnamed.view() : std::string_view(name);
		// No escaping exists for element names: written as is, the document would not load
		if (name != nullptr && !detail::is_xml_name(elementName))
			throw Exception("XML archives cannot name an element \"" + std::string(elementName) + "\", it is not a valid XML name.");

		Element* element = document.allocate_node(rapidxml::node_type::node_element, copy(elementName), nullptr, elementName.size());
		parent.element->append_node(element);
		nodes.push_back({element});
	}

	void finishNode() {
		nodes.pop_back();
		nextName = nullptr;
	}

	/// Adds the type attribute to the element just started, if Options::type_attributes asks for it
	template <class T>
	void insertType() {
		if (!options.type_attributes)
			return;

		// The demangler's spelling on purpose: it is stored in the data, type_name<T> would change it
		const auto name = util::demangle(typeid(T).name());
		nodes.back().element->append_attribute(document.allocate_attribute("type", copy(name)));
	}

private:
	/// Declaration and root element of an empty document
	void createDocument() {
		document.clear();
		nextName = nullptr;
		nodes.clear();

		Element* declaration = document.allocate_node(rapidxml::node_type::node_declaration);
		declaration->append_attribute(document.allocate_attribute("version", "1.0"));
		declaration->append_attribute(document.allocate_attribute("encoding", "utf-8"));
		document.append_node(declaration);

		Element* root = document.allocate_node(rapidxml::node_type::node_element, VIDE_XML_ROOT_TAG_NAME);
		document.append_node(root);
		nodes.push_back({root});
	}

	/// Nothing left to do once written
	void writeDocument() {
		if (nodes.empty())
			return;
		if (nodes.size() != 1)
			detail::throw_exception("XML archives cannot finish inside a value: an element is still open.");

		// Finished even if the write fails: the destructor would only repeat it
		nodes.clear();
		const int flags = options.indent ? 0 : rapidxml::print_no_indenting;
		if (rapidxml::print(std::ostreambuf_iterator<char>(*stream), document, flags).failed())
			detail::throw_exception("Failed to write the XML document to the output stream.");
	}

	/// Element of the next value; none once finished
	Node& currentNode() {
		if (nodes.empty()) [[unlikely]]
			detail::throw_exception("XML archive is finished, reset it before the next value.");
		return nodes.back();
	}

	/// Null terminated copy in the memory pool of the document, which outlives every node that points to it
	[[nodiscard]] char* copy(std::string_view text) {
		char* const result = document.allocate_string(nullptr, text.size() + 1);
		std::memcpy(result, text.data(), text.size());
		result[text.size()] = '\0';
		return result;
	}

	void writeText(std::string_view text) {
		Element* element = nodes.back().element;
		if (!text.empty() && (detail::is_xml_whitespace(text.front()) || detail::is_xml_whitespace(text.back())))
			element->append_attribute(document.allocate_attribute("xml:space", "preserve"));
		element->append_node(document.allocate_node(rapidxml::node_type::node_data, nullptr, copy(text), 0, text.size()));
	}

	template <class T>
	void writeValue(T value) {
		if constexpr (std::is_same_v<T, bool>) {
			writeText(value ? "true" : "false");
		} else if constexpr (std::is_same_v<T, char>) {
			// '\0' leaves the element empty: XML has no NUL character
			writeText(value == '\0' ? std::string_view() : std::string_view(&value, 1));
		} else {
			// Other character types are numbers: signed char and std::int8_t too
			writeText(detail::to_text(value, options.precision).view());
		}
	}

public:
	using OutputArchive::process_as;

	// No stored size: loading counts the children of the element
	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As&, const SizeTag<Size>&) {
		if (options.size_attributes)
			currentNode().element->append_attribute(document.allocate_attribute("size", "dynamic"));
	}

	template <class As, Arithmetic T>
	VIDE_FORCE_INLINE void process_as(As&, const T& value) {
		startNode();
		writeValue(value);
		finishNode();
	}

	// char and char8_t strings are text; other character types are containers of numbers: wchar_t has no
	// encoding to convert from
	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, const std::basic_string<char, Traits, Alloc>& value) {
		if (value.find('\0') != std::basic_string<char, Traits, Alloc>::npos)
			detail::throw_exception("XML archives cannot store a string with a NUL character.");

		startNode();
		insertType<std::basic_string<char, Traits, Alloc>>();
		writeText(value);
		finishNode();
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, const std::basic_string<char8_t, Traits, Alloc>& value) {
		if (value.find(u8'\0') != std::basic_string<char8_t, Traits, Alloc>::npos)
			detail::throw_exception("XML archives cannot store a string with a NUL character.");

		const std::string_view text(reinterpret_cast<const char*>(value.data()), value.size());
		if (const auto valid = detail::valid_utf8_length(text); valid != text.size())
			detail::throw_invalid_utf8("XML archives cannot store a std::u8string that is not valid UTF-8.", valid);

		startNode();
		insertType<std::basic_string<char8_t, Traits, Alloc>>();
		writeText(text);
		finishNode();
	}
};

// -------------------------------------------------------------------------------------------------

/// Loads the data of XMLOutputArchive. Parses all of the stream from its current position up front, and again at
/// reset(); the input size bounds the memory reserved for containers (VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER).
/// A named load takes the child element of that name from anywhere in its parent, an unnamed one the element
/// after the previous load, so loading may follow another order than saving:
///
///     ar.nvp("value1", value1); // In order
///     ar.nvp("value3", value3); // Not next: looked up, value2 is skipped
///     ar(value4);               // Unnamed: continues after value3
///
/// A container loads as many elements as it has children, so hand edited data stays loadable. The type and size
/// attributes are not read
class XMLInputArchive : public InputArchive<XMLInputArchive, TextArchive> {
	using Element = rapidxml::xml_node<>;

	static constexpr int parse_flags = rapidxml::parse_trim_whitespace | rapidxml::parse_no_data_nodes | rapidxml::parse_declaration_node;

	/// Element being read
	struct Node {
		Element* element;
		/// The next child to load, nullptr past the last
		Element* next;
	};

	/// Parsed in place: the document points into it
	std::vector<char> text;
	rapidxml::xml_document<> document;
	/// Name of the next value, nullptr for an unnamed one
	const char* nextName = nullptr;
	/// The root first
	std::vector<Node> nodes;

public:
	explicit XMLInputArchive(std::istream& stream) {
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

	/// Enters the next child element
	void startNode() {
		Element& element = takeNext();
		nodes.push_back({&element, element.first_node()});
	}

	void finishNode() {
		nodes.pop_back();
		nextName = nullptr;
	}

private:
	/// Parses the rest of stream and enters its root element
	void parse(std::istream& stream) {
		document.clear();
		nextName = nullptr;
		nodes.clear();
		// The root until the input proves valid: a failed reset() leaves nothing to load, not a broken document
		Element* emptyRoot = document.allocate_node(rapidxml::node_type::node_element, VIDE_XML_ROOT_TAG_NAME);
		nodes.push_back({emptyRoot, nullptr});

		text.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
		reserveMemoryBudget = text.size() * VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER;
		text.push_back('\0'); // rapidxml reads up to the terminator

		try {
			document.parse<parse_flags>(text.data());
		} catch (const rapidxml::parse_error& error) {
			const auto offset = error.where<char>() - text.data();
			throw Exception("XML parse error at offset " + std::to_string(offset) + ": " + error.what() + ".");
		}

		Element* root = document.first_node(VIDE_XML_ROOT_TAG_NAME);
		if (root == nullptr)
			throw Exception("XML root element <" VIDE_XML_ROOT_TAG_NAME "> not found.");
		nodes.back() = {root, root->first_node()};
	}

	/// The next child of the current element, or the child named nextName
	Element& takeNext() {
		Node& node = nodes.back();
		const char* const name = std::exchange(nextName, nullptr);

		if (name != nullptr && (node.next == nullptr || detail::xml_name(*node.next) != name)) {
			node.next = node.element->first_node();
			while (node.next != nullptr && detail::xml_name(*node.next) != name)
				node.next = node.next->next_sibling();

			if (node.next == nullptr)
				throw Exception("XML element <" + std::string(detail::xml_name(*node.element)) + "> has no child named <" + name + ">.");
		}

		if (node.next == nullptr)
			throw Exception("XML element <" + std::string(detail::xml_name(*node.element)) + "> has no more children to load.");

		Element& next = *node.next;
		node.next = next.next_sibling();
		return next;
	}

	template <class T>
	static void readValue(const Element& element, T& value) {
		const auto text = detail::xml_text(element);
		if constexpr (std::is_same_v<T, bool>) {
			if (text == "true")
				value = true;
			else if (text == "false")
				value = false;
			else
				throwInvalid(element, " is not a bool");

		} else if constexpr (std::is_same_v<T, char>) {
			if (text.size() > 1)
				throwInvalid(element, " is not a single char");
			value = text.empty() ? '\0' : text.front();

		} else {
			const auto result = detail::from_text(text, value);
			if (result == std::errc::result_out_of_range)
				throwInvalid(element, " is out of the range of ", util::type_name<T>);
			if (result != std::errc{})
				throwInvalid(element, " is not a valid ", util::type_name<T>);
		}
	}

	/// "XML element <x> text 'a' is not a valid int.": problem " is not a valid ", typeName "int"
	[[noreturn]] VIDE_NOINLINE static void throwInvalid(const Element& element, std::string_view problem, std::string_view typeName = {}) {
		throw Exception("XML element <" + std::string(detail::xml_name(element)) + "> text " +
				detail::quoted_excerpt(detail::xml_text(element)) + std::string(problem) + std::string(typeName) + ".");
	}

	// No excerpt of the text on purpose: it would carry the ill-formed bytes into the message
	[[noreturn]] VIDE_NOINLINE static void throwInvalidUtf8(const Element& element, std::size_t offset) {
		detail::throw_invalid_utf8("XML element <" + std::string(detail::xml_name(element)) + "> text is not valid UTF-8.", offset);
	}

public:
	using InputArchive::process_as;

	template <class As, class Size>
	VIDE_FORCE_INLINE void process_as(As&, SizeTag<Size>& tag) {
		std::size_t count = 0;
		for (const Element* child = nodes.back().element->first_node(); child != nullptr; child = child->next_sibling())
			++count;
		tag.size = detail::checked_size<size_type>(count);
	}

	template <class As, Arithmetic T>
	VIDE_FORCE_INLINE void process_as(As&, T& value) {
		readValue(takeNext(), value);
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, std::basic_string<char, Traits, Alloc>& value) {
		const auto text = detail::xml_text(takeNext());
		value.assign(text.data(), text.size());
	}

	template <class As, class Traits, class Alloc>
	VIDE_FORCE_INLINE void process_as(As&, std::basic_string<char8_t, Traits, Alloc>& value) {
		const Element& element = takeNext();
		const auto text = detail::xml_text(element);
		if (const auto valid = detail::valid_utf8_length(text); valid != text.size())
			throwInvalidUtf8(element, valid);

		// A byte copy on purpose: char8_t may not alias the char buffer of the parser, memcpy does not alias
		value.resize_and_overwrite(text.size(), [&](char8_t* data, auto size) {
			std::memcpy(data, text.data(), size);
			return size;
		});
	}
};

} // namespace vide --------------------------------------------------------------------------------

// Polymorphic support
VIDE_REGISTER_ARCHIVE(vide::XMLOutputArchive)
VIDE_REGISTER_ARCHIVE(vide::XMLInputArchive)
