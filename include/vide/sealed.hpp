#pragma once


namespace vide { // --------------------------------------------------------------------------------

/// Defines a sealed polymorphic hierarchy: the annotated base class lists every type its pointers may point to.
/// A smart pointer to the base class, or to a class below it in the hierarchy, is serialized with the dynamic type of
/// the object it owns, which must be in the list.
/// No registration, no global registry; serializing the pointers takes vide/type/sealed.hpp.
///
///     struct Move;
///     struct Attack;
///
///     struct [[=vide::sealed{^^Move, ^^Attack}]] Command {
///         virtual ~Command() = default;
///     };
///
/// Warning: Positions are the data format!
///		New entries must be placed at the end;
///		Removed entries must be replaced with ^^void (a placeholder that will throw on load).
/// A type is stored as its position, a vide::sealed_id_t: 1 for the first, 0 for null. A shared pointer stores null
/// as ref 0 instead, before any position.
template <int N>
struct sealed {
	decltype(^^void) types[N]; // decltype(^^void) is std::meta::info without including <meta>
};

template <class... Types>
sealed(Types...) -> sealed<sizeof...(Types)>;

} // namespace vide --------------------------------------------------------------------------------
