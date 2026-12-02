#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/sealed.hpp>

#include <algorithm>
#include <cstddef>
#include <limits>
#include <meta>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>


// Sealed hierarchies as every pointer serializer tells them apart; only vide/type/sealed.hpp serializes them

namespace vide::detail { // ------------------------------------------------------------------------

consteval bool isSealedAnnotation(std::meta::info annotation) {
	const std::meta::info type = remove_cv(type_of(annotation));
	return has_template_arguments(type) && template_of(type) == ^^sealed;
}

/// Appends cls and its bases carrying [[=vide::sealed{...}]] to found, once per annotation
consteval void collectSealed(std::meta::info cls, std::vector<std::meta::info>& found) {
	// A virtual base is reached once per path, its annotations count once
	if (std::ranges::contains(found, cls))
		return;
	for (const std::meta::info annotation : annotations_of(cls))
		if (isSealedAnnotation(annotation))
			found.push_back(cls);
	for (const std::meta::info base : bases_of(cls, std::meta::access_context::unchecked()))
		collectSealed(dealias(type_of(base)), found);
}

/// The class type and its bases carrying [[=vide::sealed{...}]], once per annotation; exactly one in a valid hierarchy
consteval std::vector<std::meta::info> sealedClasses(std::meta::info type) {
	std::vector<std::meta::info> found;
	collectSealed(dealias(remove_cv(type)), found);
	return found;
}

/// T and its bases carrying [[=vide::sealed{...}]]; exactly one in a valid hierarchy
template <class T>
constexpr inline auto sealed_classes_of = std::define_static_array(sealedClasses(^^T));

/// A class that is, or derives from, a class annotated with [[=vide::sealed{...}]]
template <class T>
concept in_sealed_hierarchy = std::is_class_v<T> && !sealed_classes_of<T>.empty();

// -------------------------------------------------------------------------------------------------

/// The [[=vide::sealed{...}]] on cls, which carries one
consteval std::meta::info sealedAnnotation(std::meta::info cls) {
	for (const std::meta::info annotation : annotations_of(cls))
		if (isSealedAnnotation(annotation))
			return annotation;
	std::unreachable();
}

/// types with aliases and cv-qualifiers resolved: {^^Move, ^^Step} with using Step = const Move -> {^^Move, ^^Move}
consteval std::vector<std::meta::info> resolvedSet(std::span<const std::meta::info> types) {
	std::vector<std::meta::info> set;
	for (const std::meta::info entry : types)
		set.push_back(is_type(entry) ? dealias(remove_cv(dealias(entry))) : entry);
	return set;
}

/// What is wrong with entry, a position in the set of root; empty if nothing
consteval std::string positionProblem(std::meta::info root, std::meta::info entry) {
	// Each check needs the ones before it: no type trait may see an incomplete type
	if (!is_type(entry))
		return "is not a type";
	if (is_void_type(entry))
		return {};
	if (!is_complete_type(entry))
		return "is incomplete: include its definition where the pointer is serialized";
	if (!is_convertible_type(add_pointer(entry), add_pointer(root)))
		return "is not derived from [" + diagnostic_name(root) + "] through a public, unambiguous base";
	if (is_abstract_type(entry))
		return "is abstract, no object can have it as its type";
	if (sealedClasses(entry).size() > 1)
		return "is sealed again, a hierarchy has one [[=vide::sealed{...}]]";
	return {};
}

/// What is wrong with the set of root, one diagnostic line per position; empty if nothing
consteval std::string setProblems(std::meta::info root, std::span<const std::meta::info> set) {
	std::string problems;
	constexpr std::size_t max_positions = std::numeric_limits<sealed_id_t>::max(); // Id 0 is null
	if (set.size() > max_positions)
		problems += "        " + diagnostic_number(set.size()) + " positions, at most " + diagnostic_number(max_positions) +
				" fit vide::sealed_id_t (VIDE_SEALED_ID_TYPE)\n";

	for (std::size_t index = 0; index < set.size(); ++index) {
		std::string problem = positionProblem(root, set[index]);
		if (problem.empty() && set[index] != (^^void) && std::ranges::count(set, set[index]) > 1)
			problem = "is listed more than once";
		if (!problem.empty())
			problems += "        " + diagnostic_number(index + 1) + ": [" + diagnostic_name(set[index]) + "] " + problem + "\n";
	}
	return problems;
}

/// A sealed hierarchy, evaluated once per sealed class
struct SealedHierarchy {
	/// The class carrying [[=vide::sealed{...}]]
	std::meta::info root;
	/// The listed types in position order: vide::sealed{^^Move, ^^Attack} gives {^^Move, ^^Attack}
	// One span type for every list length: nothing reading the set is instantiated per length
	std::span<const std::meta::info> set;
	/// What is wrong with set, one diagnostic line per position; empty if nothing
	std::string_view problems;
};

template <std::meta::info Root>
consteval SealedHierarchy makeSealedHierarchy() {
	// constant_of: an annotation cannot be spliced, its value can
	const std::span<const std::meta::info> set =
			std::define_static_array(resolvedSet([:constant_of(sealedAnnotation(Root)):].types));
	return {Root, set, std::define_static_string(setProblems(Root, set))};
}

template <std::meta::info Root>
constexpr inline SealedHierarchy sealed_hierarchy_of_root = makeSealedHierarchy<Root>();

/// The hierarchy of T, a class in one: the same object for every class below its sealed class
template <class T>
constexpr inline const SealedHierarchy& sealed_hierarchy = sealed_hierarchy_of_root<sealed_classes_of<T>[0]>;

/// T, or a class below it, is in the set of its hierarchy: a pointer to T can hold a listed type. False while the
/// set has problems, no type trait may see its incomplete types
template <class T>
constexpr inline bool listed_in_sealed_set = sealed_hierarchy<T>.problems.empty() &&
		std::ranges::any_of(sealed_hierarchy<T>.set, [](std::meta::info type) { return is_convertible_type(add_pointer(type), ^^T*); });

} // namespace vide::detail ------------------------------------------------------------------------
