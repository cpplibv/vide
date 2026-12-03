#pragma once

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <vide/details/polymorphic_helper.hpp>
#include <vide/details/stored_smart_ptr.hpp>
#include <vide/details/throw.hpp>
#include <vide/details/util.hpp>
#include <vide/details/validation.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>


namespace vide::detail { // -----------------------------------------------------------------------

/// One base class subobject: its type and address
struct base_class_id {
	std::type_index type;
	const void* ptr;
	std::size_t hash;

	template <class T>
	explicit base_class_id(const T* const t) :
		type(typeid(T)),
		ptr(t),
		hash(util::hash_combine(std::hash<std::type_index>{}(type), ptr)) {
	}

	bool operator==(base_class_id const& other) const noexcept {
		return type == other.type && ptr == other.ptr;
	}
};

struct base_class_id_hash {
	std::size_t operator()(base_class_id const& id) const noexcept {
		return id.hash;
	}
};

// =================================================================================================

// Non-template bases of OutputArchive and InputArchive. They hold the bookkeeping that ignores the archive type:
// one copy of its code per TU, not one per ArchiveType

/// Bookkeeping and validator providers shared by both directions
class ArchiveBase : public ValidatorProviders {
	/// Virtual bases already serialized; each is serialized once
	std::unordered_set<base_class_id, base_class_id_hash> serializedVirtualBaseClasses;

	std::vector<std::function<void()>> deferments;

	/// 0 until the archive declares one
	std::uint32_t archiveVersion = 0;

public:
	ArchiveBase() = default;
	ArchiveBase(ArchiveBase&&) noexcept = default;
	ArchiveBase& operator=(ArchiveBase&&) noexcept = default;
	virtual ~ArchiveBase() noexcept = default;

public:
	// Dependent name providers:
	using Exception = vide::Exception;

public:
	/// Serializes every value deferred with defer() so far, including the ones deferred meanwhile; each one once,
	/// a later call serializes only what was deferred since
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE void serializeDeferments() {
		// Indexes, not iterators: a deferment may add further deferments
		for (std::size_t i = 0; i < deferments.size(); i++)
			deferments[i]();
		deferments.clear();
	}

	/// Default case, does nothing
	void setNextName(const char* name) {
		(void) name;
	}

	/// Version declared by archive_version(version), 0 for an archive without one
	[[nodiscard]] std::uint32_t archive_version() const noexcept {
		return archiveVersion;
	}

protected:
	/// True on the first registration of id since the last resetState()
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE bool registerVirtualBaseClass(const base_class_id& id) {
		return serializedVirtualBaseClasses.insert(id).second;
	}

	/// Throws once a non-zero archive version is declared: an archive has one. A declared 0 passes, it looks
	/// the same as none
	void expectUndeclaredArchiveVersion() const {
		if (archiveVersion != 0)
			throw_exception("Archive version declared twice; an archive has one.");
	}

	void setArchiveVersion(std::uint32_t version) noexcept {
		archiveVersion = version;
	}

	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE void addDeferment(std::function<void()> deferment) {
		deferments.emplace_back(std::move(deferment));
	}

	/// The reset(stream) of an archive starts with it: forgets everything the previous document registered
	// Template only to improve compile time
	template <class = void>
	void resetState() {
		serializedVirtualBaseClasses.clear();
		deferments.clear();
		archiveVersion = 0;
	}
};

// =================================================================================================

class OutputArchiveBase : public ArchiveBase {
	/// Object address -> pointer ref id. Keeps a copy of each smart pointer alive, so a freed
	/// address cannot be reused by another object mid serialization (CVE-2020-11105)
	std::unordered_map<const void*, StoredOutputPointer> storedSmartPointerMap;

	/// Polymorphic type name -> id
	std::unordered_map<const char*, polymorphic_id_t> polymorphicTypeMap;
	polymorphic_id_t nextPolymorphicTypeId = 1;

	/// Types whose version is already written
	std::unordered_set<std::type_index> versionedTypes;

public:
	struct RegisterSharedPointerResult {
		StoredOutputPointer& stored;
		std::uint32_t ref = 0;
		bool new_ = false;
	};

	/// Registers a smart pointer target; shared targets get one ref id, restoring their relations on load
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE RegisterSharedPointerResult registerSmartPointer(const void* objectAddress) {
		assert(objectAddress != nullptr);
		auto& r = storedSmartPointerMap[objectAddress];
		const auto isNew = !r.isAssigned();
		if (isNew)
			r.ref = static_cast<std::uint32_t>(storedSmartPointerMap.size());
		return {r, r.ref, isNew};
	}

	struct RegisterPolymorphicTypeResult {
		polymorphic_id_t polymorphic_id = 0;
		bool new_ = false;
	};

	/// Id of a polymorphic type name; the name itself is written only on its first use
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE RegisterPolymorphicTypeResult registerPolymorphicType(const char* name) {
		auto id = polymorphicTypeMap.find(name);
		if (id != polymorphicTypeMap.end())
			return {id->second, false};

		const auto polymorphic_id = nextPolymorphicTypeId++;
		polymorphicTypeMap.insert({name, polymorphic_id});
		return {polymorphic_id, true};
	}

protected:
	/// True on the first registration of type since the last resetState()
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE bool registerVersionedType(std::type_index type) {
		return versionedTypes.insert(type).second;
	}

	// Template only to improve compile time
	template <class = void>
	void resetState() {
		ArchiveBase::resetState();
		storedSmartPointerMap.clear();
		polymorphicTypeMap.clear();
		nextPolymorphicTypeId = 1;
		versionedTypes.clear();
	}
};

// -------------------------------------------------------------------------------------------------

class InputArchiveBase : public ArchiveBase {
	/// Default until the archive sets its own: cheap enough to lose to a forged size tag,
	/// still spares the reallocations of small containers
	static constexpr std::size_t defaultReserveMemoryBudget = 64 * 1024;

	/// Pointer ref id -> loaded pointer. Entries are used by address: relies on the node stability of unordered_map
	std::unordered_map<std::uint32_t, StoredInputPointer> storedSmartPointerMap;

	std::unordered_map<polymorphic_id_t, polymorphic_detail::InputSerializers> polymorphicTypeMap;

	/// Type -> version read for it
	std::unordered_map<std::type_index, std::uint32_t> versionedTypes;

protected:
	/// Bytes deserialization may reserve up front, before the data proves its size. Bounded on
	/// purpose: one malicious size tag could claim all memory. Archives set it, 2-8x the raw
	/// data size recommended
	std::size_t reserveMemoryBudget = defaultReserveMemoryBudget;

public:
	struct RegisterSmartPointerResult {
		StoredInputPointer& stored;
		bool new_ = false;
	};

	/// Entry of a pointer ref id read from the archive; new_ until the caller fills it
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE RegisterSmartPointerResult registerSmartPointer(const std::uint32_t ref) {
		assert(ref != 0);
		auto& stored = storedSmartPointerMap[ref];
		return {stored, stored.family == nullptr};
	}

	struct RegisterPolymorphicTypeResult {
		polymorphic_detail::InputSerializers& serializer;
		bool new_ = false;
	};

	/// Serializers of a polymorphic id; on new_ the caller initializes them
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE RegisterPolymorphicTypeResult registerPolymorphicType(polymorphic_id_t polymorphic_id) {
		auto r = polymorphicTypeMap.emplace(polymorphic_id, polymorphic_detail::InputSerializers{});
		return {r.first->second, r.second};
	}

protected:
	/// Version read earlier for type, nullptr before its first load
	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE const std::uint32_t* findLoadedVersion(std::type_index type) const {
		const auto it = versionedTypes.find(type);
		return it != versionedTypes.end() ? &it->second : nullptr;
	}

	// Template and VIDE_NOINLINE only to improve compile time
	template <class = void>
	VIDE_NOINLINE void addLoadedVersion(std::type_index type, std::uint32_t version) {
		versionedTypes.emplace(type, version);
	}

	// Template only to improve compile time
	template <class = void>
	void resetState() {
		ArchiveBase::resetState();
		storedSmartPointerMap.clear();
		polymorphicTypeMap.clear();
		versionedTypes.clear();
		reserveMemoryBudget = defaultReserveMemoryBudget;
	}
};

} // namespace vide::detail ------------------------------------------------------------------------
