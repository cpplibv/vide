#pragma once

#include <vide/details/util.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <meta>
#include <span>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <vector>


namespace vide::detail { // ------------------------------------------------------------------------

/// Cast from a polymorphic type to one of its polymorphic bases, through void pointers
struct PolymorphicBaseCast {
	const std::type_info* base;
	void* (*upcast)(void* object);
};

/// Polymorphic base a pointer cannot be restored through: the object holds it more than once
struct AmbiguousPolymorphicBase {
	const std::type_info* base;
	/// Base subobjects in the object, 2 or more
	std::size_t subobjects;
};

/// Polymorphic bases of a type, collected through reflection at compile time
struct PolymorphicBases {
	const std::type_info* type;
	/// Bases with exactly one, publicly accessible, subobject
	std::span<const PolymorphicBaseCast> casts;
	std::span<const AmbiguousPolymorphicBase> ambiguous;
};

} // namespace vide::detail ========================================================================
namespace vide::polymorphic_bases_detail { // ------------------------------------------------------

struct Node {
	std::meta::info type;
	/// One per non-virtual path from the most derived type, plus one shared by every virtual path
	std::size_t subobjects = 0;
	bool reachedVirtually = false;
};

/// Adds the polymorphic bases of cls to nodes; cls itself occurs occurrences times in the object
consteval void collect(std::meta::info cls, std::size_t occurrences, std::vector<Node>& nodes) {
	for (const std::meta::info base : bases_of(cls, std::meta::access_context::unchecked())) {
		const std::meta::info type = dealias(type_of(base));
		// A class with a polymorphic base is polymorphic itself: no polymorphic base above a non-polymorphic one
		if (!is_polymorphic_type(type))
			continue;

		auto node = std::ranges::find(nodes, type, &Node::type);
		if (node == nodes.end())
			node = nodes.insert(nodes.end(), Node{type});

		if (!is_virtual(base)) {
			node->subobjects += occurrences;
			collect(type, occurrences, nodes);
		} else if (!node->reachedVirtually) {
			node->reachedVirtually = true;
			++node->subobjects;
			collect(type, 1, nodes);
		}
		// Otherwise the shared virtual subobject, its bases are counted already
	}
}

consteval std::vector<Node> polymorphicBases(std::meta::info type) {
	std::vector<Node> nodes;
	collect(type, 1, nodes);
	return nodes;
}

/// Bases a pointer to type converts to: a single subobject and a public path to it
consteval std::vector<std::meta::info> castableBases(std::meta::info type) {
	std::vector<std::meta::info> bases;
	for (const Node& node : polymorphicBases(type))
		if (node.subobjects == 1 && is_convertible_type(add_pointer(type), add_pointer(node.type)))
			bases.push_back(node.type);
	return bases;
}

consteval std::vector<Node> ambiguousBases(std::meta::info type) {
	std::vector<Node> bases;
	for (const Node& node : polymorphicBases(type))
		if (node.subobjects > 1)
			bases.push_back(node);
	return bases;
}

template <class T, class Base>
void* upcast(void* object) {
	return static_cast<Base*>(static_cast<T*>(object));
}

template <class T, class Base>
constexpr inline detail::PolymorphicBaseCast base_cast{&typeid(Base), &upcast<T, Base>};

template <class T>
consteval auto makeCasts() {
	static constexpr auto bases = std::define_static_array(castableBases(^^T));
	std::array<detail::PolymorphicBaseCast, bases.size()> casts;
	[[maybe_unused]] std::size_t index = 0; // Unused without bases to cast to
	template for (constexpr std::meta::info base : bases)
		casts[index++] = base_cast<T, typename [:base:]>;
	return casts;
}

template <class T>
consteval auto makeAmbiguous() {
	static constexpr auto bases = std::define_static_array(ambiguousBases(^^T));
	std::array<detail::AmbiguousPolymorphicBase, bases.size()> ambiguous;
	[[maybe_unused]] std::size_t index = 0; // Unused without ambiguous bases
	template for (constexpr Node base : bases)
		ambiguous[index++] = {&typeid(typename [:base.type:]), base.subobjects};
	return ambiguous;
}

template <class T>
constexpr inline auto casts = makeCasts<T>();

template <class T>
constexpr inline auto ambiguous = makeAmbiguous<T>();

} // namespace vide::polymorphic_bases_detail ======================================================
namespace vide::detail { // ------------------------------------------------------------------------

template <class T>
constexpr inline PolymorphicBases polymorphic_bases{
		&typeid(T), polymorphic_bases_detail::casts<T>, polymorphic_bases_detail::ambiguous<T>};

/// Cast from the type of bases to base; nullptr for the type itself. Throws for a base it cannot pass through
// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
VIDE_NOINLINE const PolymorphicBaseCast* findPolymorphicBase(const PolymorphicBases& bases, const std::type_info& base, const char* loadSave) {
	if (base == *bases.type)
		return nullptr;
	for (const PolymorphicBaseCast& cast : bases.casts)
		if (*cast.base == base)
			return &cast;

	const std::string typeName = util::demangle(bases.type->name());
	const std::string baseName = util::demangle(base.name());
	for (const AmbiguousPolymorphicBase& ambiguous : bases.ambiguous)
		if (*ambiguous.base == base)
			throw Exception(std::string("Trying to ") + loadSave + " a polymorphic '" + typeName + "' through a pointer to '" + baseName +
					"', an ambiguous base: it holds " + std::to_string(ambiguous.subobjects) + " '" + baseName + "' subobjects.\n"
					"Point to it through a base it holds only once.");
	throw Exception(std::string("Trying to ") + loadSave + " a polymorphic '" + typeName + "' through a pointer to '" + baseName +
			"', which is not a public base of it.");
}

/// Pointer to the base subobject of the T at object, an UpcastFn
template <class T>
void* polymorphicUpcast(void* object, const std::type_info& base) {
	const PolymorphicBaseCast* cast = findPolymorphicBase(polymorphic_bases<std::remove_cv_t<T>>, base, "load");
	return cast ? cast->upcast(object) : object;
}

/// Throws unless a pointer to base restores T. Matches OutputSerializers::checkBase
template <class T>
void polymorphicCheckBase(const std::type_info& base) {
	findPolymorphicBase(polymorphic_bases<std::remove_cv_t<T>>, base, "save");
}

} // namespace vide::detail ------------------------------------------------------------------------
