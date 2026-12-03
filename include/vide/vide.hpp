#pragma once

#include <vide/access.hpp>
#include <vide/base_class.hpp>
#include <vide/binary_data.hpp>
#include <vide/binary_serializable_type.hpp>
#include <vide/concept.hpp>
#include <vide/deferred_data.hpp>
#include <vide/details/archive_base.hpp>
#include <vide/details/diagnostic.hpp>
#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/stored_smart_ptr.hpp>
#include <vide/details/throw.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/size_tag.hpp>
#include <vide/type/common.hpp>
#include <vide/type/enum.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>


namespace vide {

/// Archive traits, passed as the Flags of OutputArchive and InputArchive: is_text_archive, is_binary_archive
enum Flags {
	TextArchive = 1u << 0u,
	BinaryArchive = 1u << 1u,
};

/// Makes an archive available to polymorphic types registered after this point, right after its definition is a
/// good place. Only needed for pointers to polymorphic types; the archives of vide are registered
#define VIDE_REGISTER_ARCHIVE(Archive) \
	namespace vide::archive_registry { \
	void registered(Archive*); \
	} /* namespace vide::archive_registry */

namespace detail {

template <class T>
consteval std::string_view incomplete_type_message() {
	return diagnostic_message(
			"    ERROR: Vide cannot serialize the incomplete type [" + diagnostic_name<T>() + "].\n"
			"    Include its definition before serializing it.\n");
}

/// Names T and Archive: the instantiation context that would tell them is often dozens of lines up
template <class Archive, class T>
consteval std::string_view missing_serializer_message() {
	const auto type = std::string{std::meta::display_string_of(^^T)};
	std::string text = "    ERROR: Vide could not find a serializer for [" + diagnostic_name<T>() + "] with archive [" + diagnostic_name<Archive>() + "].\n";
	if (type.starts_with("std::") || type.starts_with("boost::"))
		text += "    Most library types are covered by the vide/type/* headers, is the matching one missing?\n";

	text += "    Specialize vide::serializer<T> OR add one of the member serializers: serialize, save/load, save_minimal/load_minimal.\n"
			"\n"
			"    As member serialize:\n"
			"\n"
			"        template <typename Archive>\n"
			"        void serialize(Archive& ar) {\n"
			"            ar.nvp(\"member1\", member1);\n"
			"        }\n"
			"\n"
			"    As global vide::serializer<T>:\n"
			"\n"
			"        template <>\n"
			"        struct vide::serializer<" + type + "> {\n"
			"            template <typename Archive>\n"
			"            static void serialize(Archive& ar, " + type + "& var, std::uint32_t) {\n"
			"                ar.nvp(\"member1\", var.member1);\n"
			"            }\n"
			"        };\n";
	return diagnostic_message(text);
}

/// True when text archives open a node for T; minimal types are written as a bare value.
/// A variable template on purpose: binary archives never evaluate minimal_with
template <bool TextArchive, class As, class T>
constexpr inline bool uses_node = false;

template <class As, class T>
constexpr inline bool uses_node<true, As, T> = !minimal_with<As, T>;

} // namespace detail

/// Base of every output archive. A custom archive derives from it as ArchiveType (CRTP) and takes over the
/// types it stores differently with process_as overloads of its own
/// @tparam Flags vide::Flags of the archive: TextArchive, BinaryArchive
template <class ArchiveType, std::uint32_t Flags = 0>
class OutputArchive : public detail::OutputArchiveBase {
public:
	static constexpr bool enforce_validation = true;
	static constexpr bool is_proxy = false;
	static constexpr bool is_output = true;
	static constexpr bool is_input = false;
	/// Names values and opens a node per object: JSON, XML
	static constexpr bool is_text_archive = (Flags & vide::TextArchive) != 0;
	/// Ignores names and has binary_data(): binary, portable binary
	static constexpr bool is_binary_archive = (Flags & vide::BinaryArchive) != 0;

	/// Writes a type attribute on every node: XMLOutputArchive with type_attributes
	static constexpr bool inserts_type_attribute = false;

	/// True when binary_data() can serialize a run of T in one block
	template <typename T>
	static constexpr bool supports_binary = is_binary_archive && binary_serializable_type<T>;

public:
	using size_type = vide::size_type;

public:
	OutputArchive() = default;
	OutputArchive(const OutputArchive&) = delete;
	OutputArchive& operator=(const OutputArchive&) & = delete;
	OutputArchive(OutputArchive&&) noexcept = default;
	OutputArchive& operator=(OutputArchive&&) & noexcept = default;

public:
	/// Serializes an unnamed value; chainable: ar(a)(b)(c)
	template <typename T, typename... Validators>
	ArchiveType& operator()(T&& var, const Validators&... validators) {
		auto& self = static_cast<ArchiveType&>(*this);
		if constexpr (ArchiveType::enforce_validation)
			(validators(var), ...); // Output archive check before save
		self.process_as(self, var);
		return self;
	}

	/// Serializes a named value; binary archives ignore the name
	template <typename T, typename... Validators>
	ArchiveType& nvp(const char* name, T&& var, const Validators&... validators) {
		auto& self = static_cast<ArchiveType&>(*this);
		if constexpr (ArchiveType::enforce_validation)
			(validators(var), ...); // Output archive check before save
		self.setNextName(name);
		self.process_as(self, var);
		return self;
	}

	/// Serializes the Base subobject of derivedThis
	template <typename Base, typename Derived>
	ArchiveType& base_class(const Derived* derivedThis) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, BaseClass<Base>(derivedThis));
		return self;
	}

	/// Serializes the virtual Base subobject of derivedThis, once per object
	template <typename Base, typename Derived>
	ArchiveType& virtual_base_class(const Derived* derivedThis) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, VirtualBaseClass<Base>(derivedThis));
		return self;
	}

	/// Serializes var at the next serializeDeferments() instead of here. A saved rvalue is copied until then
	template <typename T>
	ArchiveType& defer(T&& var) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, DeferredData<T>{std::forward<T>(var)});
		return self;
	}

	/// Serializes size elements starting at data as one block of raw memory
	template <binary_serializable_type T>
	ArchiveType& binary_data(const T* data, std::size_t size) requires is_binary_archive {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, BinaryData<sizeof(T)>{const_cast<T*>(data), size});
		return self;
	}

	/// No-op: only loading has data to skip
	template <typename T, typename... Validators>
	ArchiveType& ignore(const Validators&...) {
		return static_cast<ArchiveType&>(*this);
	}

	/// No-op: only loading has data to skip
	template <typename T, typename... Validators>
	ArchiveType& nvp_ignore(const char* name, const Validators&...) {
		(void) name;
		return static_cast<ArchiveType&>(*this);
	}

	using OutputArchiveBase::archive_version;

	/// Writes version as the archive version, archive_version() returns it from then on. Opt-in: an archive
	/// without one stores nothing. Call it once and first, before any value: the version then covers the whole
	/// archive, and a loader can read it before deciding what to load. Throws on a second call
	std::uint32_t archive_version(std::uint32_t version) {
		expectUndeclaredArchiveVersion();
		static_cast<ArchiveType&>(*this).nvp(VIDE_ARCHIVE_VERSION_TAG_NAME, version);
		setArchiveVersion(version);
		return version;
	}

	/// Serializes the number of elements of a container, ahead of the elements.
	/// Throws when size does not fit size_type
	ArchiveType& size_tag(std::uint64_t size) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, SizeTag<size_type>{detail::checked_size<size_type>(size)});
		return self;
	}

	void verify(bool pass, std::string_view message) const {
		if constexpr (ArchiveType::enforce_validation)
			if (!pass)
				detail::throw_validation_failed(message);
	}

	/// Completes the archive: serializes the pending deferments. Archives with a document to end extend it
	void finish() {
		serializeDeferments();
	}

public:
	// Archives intercept types with more specialized process_as overloads, everything else ends up here.
	// As is the archive the serializers see: the archive itself or a proxy over it
	template <class As, class T>
	void process_as(As& as, const T& var) {
		// Failed checks are branches of their own: the serialization code stays uninstantiated, so a mistake
		// gives one error and no follow-ups from the call that cannot compile
		if constexpr (!std::meta::is_complete_type(^^T)) {
			static_assert(false, detail::incomplete_type_message<T>());
		} else if constexpr (!serializable_with<As, T> && !serializable_with<ArchiveType, T>) {
			static_assert(false, detail::missing_serializer_message<ArchiveType, T>());
		} else {
			auto& self = static_cast<ArchiveType&>(*this);
			static constexpr bool node = detail::uses_node<ArchiveType::is_text_archive, As, T>;

			if constexpr (node) {
				self.startNode();
				if constexpr (ArchiveType::inserts_type_attribute)
					self.template insertType<T>();
			}

			std::uint32_t version = 0;
			if constexpr (is_versioned_class<T>) {
				version = serializer<T>::serialize_class_version;
				if (registerVersionedType(typeid(T)))
					self.nvp(VIDE_CLASS_VERSION_TAG_NAME, version);
			}

			if constexpr (serializable_with<As, T>) {
				if constexpr (uses_default_serializer<T>)
					access::serialize_members(as, const_cast<T&>(var), version);
				else
					serializer<T>::serialize(as, const_cast<T&>(var), version);
			} else {
				// T cannot be serialized with the proxy type: the archive itself serializes it
				if constexpr (uses_default_serializer<T>)
					access::serialize_members(self, const_cast<T&>(var), version);
				else
					serializer<T>::serialize(self, const_cast<T&>(var), version);
			}

			if constexpr (node)
				self.finishNode();
		}
	}

	// The node of the tag is the node of the base: both are opened by the generic process_as
	template <class As, class T>
	void process_as(As& as, const BaseClass<T>& tag) {
		as.process_as(as, *tag.base_ptr);
	}

	// Serialized later, out of place: a name given here has no node to land on
	template <class As, class T>
	void process_as(As&, const DeferredData<T>& tag) {
		discardNextName();
		std::function<void()> deferment([this, tag] {
			auto& self = static_cast<ArchiveType&>(*this);
			self.process_as(self, tag.value);
		});
		addDeferment(std::move(deferment));
	}

	// Once per object: a diamond reaches the same virtual base on every path. A skipped one writes
	// nothing, not even its name
	template <class As, class T>
	void process_as(As& as, const VirtualBaseClass<T>& tag) {
		if (registerVirtualBaseClass(detail::base_class_id(tag.base_ptr)))
			as.process_as(as, *tag.base_ptr);
		else
			discardNextName();
	}

private:
	void discardNextName() {
		static_cast<ArchiveType&>(*this).setNextName(nullptr);
	}
}; // class OutputArchive

/// Base of every input archive. A custom archive derives from it as ArchiveType (CRTP) and takes over the
/// types it stores differently with process_as overloads of its own
/// @tparam Flags vide::Flags of the archive: TextArchive, BinaryArchive
template <class ArchiveType, std::uint32_t Flags = 0>
class InputArchive : public detail::InputArchiveBase {
public:
	static constexpr bool enforce_validation = true;
	static constexpr bool is_proxy = false;
	static constexpr bool is_output = false;
	static constexpr bool is_input = true;
	/// Names values and opens a node per object: JSON, XML
	static constexpr bool is_text_archive = (Flags & vide::TextArchive) != 0;
	/// Ignores names and has binary_data(): binary, portable binary
	static constexpr bool is_binary_archive = (Flags & vide::BinaryArchive) != 0;

	/// True when binary_data() can serialize a run of T in one block
	template <typename T>
	static constexpr bool supports_binary = is_binary_archive && binary_serializable_type<T>;

public:
	using size_type = vide::size_type;

public:
	InputArchive() = default;
	InputArchive(const InputArchive&) = delete;
	InputArchive& operator=(const InputArchive&) & = delete;
	InputArchive(InputArchive&&) noexcept = default;
	InputArchive& operator=(InputArchive&&) & noexcept = default;

public:
	/// Serializes an unnamed value; chainable: ar(a)(b)(c)
	template <typename T, typename... Validators>
	ArchiveType& operator()(T&& var, const Validators&... validators) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.process_as(self, var);
		if constexpr (ArchiveType::enforce_validation)
			(validators(var), ...); // Input archive validate after load
		return self;
	}

	/// Serializes a named value; binary archives ignore the name
	template <typename T, typename... Validators>
	ArchiveType& nvp(const char* name, T&& var, const Validators&... validators) {
		auto& self = static_cast<ArchiveType&>(*this);
		self.setNextName(name);
		self.process_as(self, var);
		if constexpr (ArchiveType::enforce_validation)
			(validators(var), ...); // Input archive validate after load
		return self;
	}

	/// Serializes the Base subobject of derivedThis
	template <typename Base, typename Derived>
	ArchiveType& base_class(const Derived* derivedThis) {
		auto& self = static_cast<ArchiveType&>(*this);
		BaseClass<Base> tag(derivedThis);
		self.process_as(self, tag);
		return self;
	}

	/// Serializes the virtual Base subobject of derivedThis, once per object
	template <typename Base, typename Derived>
	ArchiveType& virtual_base_class(const Derived* derivedThis) {
		auto& self = static_cast<ArchiveType&>(*this);
		VirtualBaseClass<Base> tag(derivedThis);
		self.process_as(self, tag);
		return self;
	}

	/// Serializes var at the next serializeDeferments() instead of here
	template <typename T>
	ArchiveType& defer(T& var) {
		auto& self = static_cast<ArchiveType&>(*this);
		DeferredData<T&> tag{var};
		self.process_as(self, tag);
		return self;
	}

	/// Serializes size elements starting at data as one block of raw memory
	template <binary_serializable_type T>
	ArchiveType& binary_data(T* data, std::size_t size) requires (is_binary_archive && !std::is_const_v<T>) {
		auto& self = static_cast<ArchiveType&>(*this);
		BinaryData<sizeof(T)> tag{data, size};
		self.process_as(self, tag);
		return self;
	}

	template <typename T, typename... Validators>
	ArchiveType& ignore(const Validators&... validators) {
		T var;
		return (*this)(var, validators...);
	}

	template <typename T, typename... Validators>
	ArchiveType& nvp_ignore(const char* name, const Validators&... validators) {
		T var;
		return nvp(name, var, validators...);
	}

	template <typename T, typename... Validators>
	[[nodiscard]] T load(const Validators&... validators) {
		T var;
		(*this)(var, validators...);
		return var;
	}

	template <typename T, typename... Validators>
	[[nodiscard]] T nvp_load(const char* name, const Validators&... validators) {
		T var;
		nvp(name, var, validators...);
		return var;
	}

	using InputArchiveBase::archive_version;

	/// Loads the archive version written by archive_version(version) of the output archive and returns it,
	/// archive_version() returns it from then on. current, the version this program writes, is unused: it keeps
	/// save and load code alike. A version newer than current loads as is, rejecting it is up to the caller.
	/// Call it once and first, like on save. Throws on a second call
	std::uint32_t archive_version([[maybe_unused]] std::uint32_t current) {
		expectUndeclaredArchiveVersion();
		std::uint32_t version = 0;
		static_cast<ArchiveType&>(*this).nvp(VIDE_ARCHIVE_VERSION_TAG_NAME, version);
		setArchiveVersion(version);
		return version;
	}

	/// Serializes the number of elements of a container, ahead of the elements.
	/// Untrusted: size the container through claim_reserve_budget() or validate_read_size()
	ArchiveType& size_tag(size_type& size) {
		auto& self = static_cast<ArchiveType&>(*this);
		SizeTag<size_type&> tag{size};
		self.process_as(self, tag);
		return self;
	}

	[[nodiscard]] size_type size_tag() {
		size_type size{};
		size_tag(size);
		return size;
	}

	void verify(bool pass, std::string_view message) const {
		if constexpr (ArchiveType::enforce_validation)
			if (!pass)
				detail::throw_validation_failed(message);
	}

	/// Loads the pending deferments; the mirror of finish() on save
	void finish() {
		serializeDeferments();
	}

	/// Claims room for up to numElements of T from the reserve budget and returns the number of T to reserve up
	/// front. The budget, VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER times the input size, is shared by the whole
	/// archive: a forged size cannot allocate more. Spent once claimed, so claim right before a reserve only.
	/// Elements past the claim are added one by one, each loaded first
	template <typename T>
	[[nodiscard]] std::size_t claim_reserve_budget(size_type numElements) {
		// Divided, not multiplied: numElements * sizeof(T) of a forged size can wrap around to a small number
		const std::size_t budgetElements = reserveMemoryBudget / sizeof(T);
		const std::size_t claimedElements = numElements <= budgetElements ? static_cast<std::size_t>(numElements) : budgetElements;
		reserveMemoryBudget -= claimedElements * sizeof(T);
		return claimedElements;
	}

	/// Throws unless numElements of T fit the unread input, before resizing for a binary_data() load.
	/// unread_bytes() of the archive reports them
	template <typename T> requires is_binary_archive
	void validate_read_size(size_type numElements) {
		// Divided, not multiplied, like claim_reserve_budget()
		if (numElements > static_cast<ArchiveType&>(*this).unread_bytes() / sizeof(T))
			detail::throw_read_size_failed(numElements, sizeof(T));
	}

	/// Loads the class version of T at its first occurrence in the archive; later calls return the same one
	template <class T>
	std::uint32_t loadClassVersion() {
		if (const auto loaded = findLoadedVersion(typeid(T)))
			return *loaded;

		std::uint32_t version;
		static_cast<ArchiveType&>(*this).nvp(VIDE_CLASS_VERSION_TAG_NAME, version);
		addLoadedVersion(typeid(T), version);
		return version;
	}

public:
	// Archives intercept types with more specialized process_as overloads, everything else ends up here.
	// As is the archive the serializers see: the archive itself or a proxy over it
	template <class As, class T>
	void process_as(As& as, T& var) {
		// Failed checks are branches of their own: the serialization code stays uninstantiated, so a mistake
		// gives one error and no follow-ups from the call that cannot compile
		if constexpr (!std::meta::is_complete_type(^^T)) {
			static_assert(false, detail::incomplete_type_message<T>());
		} else if constexpr (!serializable_with<As, T> && !serializable_with<ArchiveType, T>) {
			static_assert(false, detail::missing_serializer_message<ArchiveType, T>());
		} else {
			auto& self = static_cast<ArchiveType&>(*this);
			static constexpr bool node = detail::uses_node<ArchiveType::is_text_archive, As, T>;

			if constexpr (node)
				self.startNode();

			std::uint32_t version = 0;
			if constexpr (is_versioned_class<T>)
				version = loadClassVersion<T>();

			if constexpr (serializable_with<As, T>) {
				if constexpr (uses_default_serializer<T>)
					access::serialize_members(as, var, version);
				else
					serializer<T>::serialize(as, var, version);
			} else {
				// T cannot be serialized with the proxy type: the archive itself serializes it
				if constexpr (uses_default_serializer<T>)
					access::serialize_members(self, var, version);
				else
					serializer<T>::serialize(self, var, version);
			}

			if constexpr (node)
				self.finishNode();
		}
	}

	// The node of the tag is the node of the base: both are opened by the generic process_as
	template <class As, class T>
	void process_as(As& as, BaseClass<T>& tag) {
		as.process_as(as, *tag.base_ptr);
	}

	// Serialized later, out of place: a name given here has no node to land on
	template <class As, class T>
	void process_as(As&, DeferredData<T>& tag) {
		discardNextName();
		std::function<void()> deferment([this, tag] {
			auto& self = static_cast<ArchiveType&>(*this);
			self.process_as(self, tag.value);
		});
		addDeferment(std::move(deferment));
	}

	// Once per object: a diamond reaches the same virtual base on every path. A skipped one writes
	// nothing, not even its name
	template <class As, class T>
	void process_as(As& as, VirtualBaseClass<T>& tag) {
		if (registerVirtualBaseClass(detail::base_class_id(tag.base_ptr)))
			as.process_as(as, *tag.base_ptr);
		else
			discardNextName();
	}

private:
	void discardNextName() {
		static_cast<ArchiveType&>(*this).setNextName(nullptr);
	}
}; // class InputArchive

} // namespace vide
