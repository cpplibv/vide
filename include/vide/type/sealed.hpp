#pragma once

#include <vide/details/diagnostic.hpp>
#include <vide/details/sealed_hierarchy.hpp>
#include <vide/details/smart_ptr_protocol.hpp>
#include <vide/details/util.hpp>
#include <vide/details/vide_types.hpp>
#include <vide/exception.hpp>
#include <vide/macros.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_traits.hpp>
#include <vide/type/memory.hpp>

#include <cstddef>
#include <cstdint>
#include <meta>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>


namespace vide::sealed_detail { // -----------------------------------------------------------------

/// The set as written: "vide::sealed{^^Move, ^^Attack}"
consteval std::string set_spelling(std::span<const std::meta::info> set) {
	std::string entries;
	for (const std::meta::info entry : set)
		entries += std::string(entries.empty() ? "^^" : ", ^^") + display_string_of(entry);
	return "vide::sealed{" + entries + "}";
}

template <class Pointer, class T>
consteval std::string_view sealed_twice_message() {
	std::string classes;
	for (const std::meta::info cls : detail::sealed_classes_of<T>)
		classes += (classes.empty() ? "[" : ", [") + detail::diagnostic_name(cls) + "]";
	return detail::diagnostic_message(
			"    ERROR: Vide cannot serialize [" + detail::diagnostic_name<Pointer>() + "]: the hierarchy of [" + detail::diagnostic_name<T>() + "]\n"
			"    is sealed more than once, by " + classes + ". A hierarchy has one [[=vide::sealed{...}]], on one class.\n");
}

template <class Pointer, class T>
consteval std::string_view not_polymorphic_message() {
	return detail::diagnostic_message(
			"    ERROR: Vide cannot serialize [" + detail::diagnostic_name<Pointer>() + "]: the sealed [" + detail::diagnostic_name(detail::sealed_hierarchy<T>.root) + "]\n"
			"    has no virtual function, a pointer to it cannot tell the type of its object. Give it a virtual destructor.\n");
}

template <class Pointer, class T>
consteval std::string_view invalid_set_message() {
	constexpr const detail::SealedHierarchy& hierarchy = detail::sealed_hierarchy<T>;
	return detail::diagnostic_message(
			"    ERROR: Vide cannot serialize [" + detail::diagnostic_name<Pointer>() + "]: the sealed [" + detail::diagnostic_name(hierarchy.root) + "]\n"
			"    lists " + set_spelling(hierarchy.set) + ", which has invalid positions:\n" +
			std::string(hierarchy.problems) +
			"    Positions are the stored ids: fix them in place, never reorder. ^^void holds the place of a removed type.\n");
}

template <class Pointer, class T>
consteval std::string_view unlisted_type_message() {
	constexpr const detail::SealedHierarchy& hierarchy = detail::sealed_hierarchy<T>;
	return detail::diagnostic_message(
			"    ERROR: Vide cannot serialize [" + detail::diagnostic_name<Pointer>() + "]: [" + detail::diagnostic_name<T>() + "] derives from the sealed [" +
			detail::diagnostic_name(hierarchy.root) + "],\n"
			"    but neither it nor a class below it is in " + set_spelling(hierarchy.set) + ".\n"
			"    Add ^^" + std::string(util::type_name<T>) + " to the end of the set to serialize it.\n");
}

// -------------------------------------------------------------------------------------------------

/// Why position E cannot load into a pointer: "it is 'v2::Attack'"
template <class E>
constexpr inline std::string_view unholdable_reason = std::define_static_string("it is '" + std::string(util::type_name<E>) + "'");

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwUnsealedType(const std::type_info& type, std::string_view pointer) {
	throw Exception("Cannot save a '" + util::demangle(type.name()) + "' through a pointer to '" + std::string(pointer) +
			"': it is not in the sealed set. Add it to the end of the vide::sealed{...}.");
}

// Template and VIDE_NOINLINE only to improve compile time
template <class = void>
[[noreturn]] VIDE_NOINLINE void throwUnloadable(std::uintmax_t id, std::string_view pointer, std::string_view reason) {
	throw Exception("Cannot load sealed type id " + std::to_string(id) + " into a pointer to '" + std::string(pointer) + "': " +
			std::string(reason) + ".");
}

} // namespace vide::sealed_detail =================================================================
namespace vide { // --------------------------------------------------------------------------------

/// Pointers into sealed hierarchies, of every type smart_ptr_traits describes. Stored with the position of the dynamic
/// type in the set of the hierarchy; a pointer that is not shared stores null as position 0
template <class Pointer>
		requires detail::sealed_smart_ptr<Pointer>
struct serializer<Pointer> {
	using Protocol = detail::smart_ptr_protocol<Pointer>;
	using T = typename Protocol::value_type;
	static constexpr const detail::SealedHierarchy& hierarchy = detail::sealed_hierarchy<T>;

	template <class Archive>
	static void serialize(Archive& ar, Pointer& var, std::uint32_t) {
		// Type traits only after the set checks out: they would see its incomplete types
		if constexpr (detail::sealed_classes_of<T>.size() > 1)
			static_assert(false, sealed_detail::sealed_twice_message<Pointer, T>());
		else if constexpr (!is_polymorphic_type(hierarchy.root))
			static_assert(false, sealed_detail::not_polymorphic_message<Pointer, T>());
		else if constexpr (!hierarchy.problems.empty())
			static_assert(false, sealed_detail::invalid_set_message<Pointer, T>());
		else if constexpr (!detail::listed_in_sealed_set<T>)
			static_assert(false, sealed_detail::unlisted_type_message<Pointer, T>());
		else if constexpr (!Protocol::described)
			static_assert(false, detail::undescribed_smart_ptr_message<Pointer>());
		else if constexpr (Archive::is_output)
			save(ar, var);
		else
			load(ar, var);
	}

private:
	template <class Archive>
	static void save(Archive& ar, const Pointer& var) {
		const void* object = Protocol::template saveHead<detail::NullMarker::type_id>(ar, var);
		if (object == nullptr) {
			if constexpr (!Protocol::shared)
				// sealed_id_t 0 represents null, real type indices are offset by 1
				ar.nvp("type", sealed_id_t{0});
			return;
		}

		const std::type_info& type = typeid(*var);
		template for (constexpr std::size_t index : std::views::indices(hierarchy.set.size())) {
			using E = typename [:hierarchy.set[index]:];
			if constexpr (std::is_convertible_v<E*, T*>) {
				if (type == typeid(E)) {
					ar.nvp("type", static_cast<sealed_id_t>(index + 1));
					ar.nvp("data", *static_cast<const E*>(object));
					return;
				}
			}
		}

		sealed_detail::throwUnsealedType(type, util::type_name<T>);
	}

	template <class Archive>
	static void load(Archive& ar, Pointer& var) {
		const auto pending = Protocol::template loadHead<detail::NullMarker::type_id>(ar, var);
		if (!pending)
			return;

		sealed_id_t id;
		ar.nvp("type", id);
		if constexpr (!Protocol::shared) {
			// sealed_id_t 0 represents null, real type indices are offset by 1
			if (id == 0) {
				var = Pointer();
				return;
			}
		}

		template for (constexpr std::size_t index : std::views::indices(hierarchy.set.size())) {
			if (id == index + 1) {
				using E = typename [:hierarchy.set[index]:];
				if constexpr (std::is_convertible_v<E*, T*>)
					Protocol::template loadNew<E>(ar, var, pending);
				else if constexpr (std::is_void_v<E>)
					sealed_detail::throwUnloadable(id, util::type_name<T>, "the position is reserved");
				else // A class above T, or beside it
					sealed_detail::throwUnloadable(id, util::type_name<T>, sealed_detail::unholdable_reason<E>);
				return;
			}
		}

		sealed_detail::throwUnloadable(id, util::type_name<T>, "no such position, the data may come from a newer version of the program");
	}
};

} // namespace vide --------------------------------------------------------------------------------
