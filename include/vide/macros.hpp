/// @file
/// User overridable configuration; define any of these before including vide, or project wide
/// @ingroup Utility

#pragma once

#include <cstdint>


/// VIDE_DLL_EXPORT: visible outside its shared library, as the polymorphic registrars and the dynamic init
/// functions have to be.
#if defined(_MSC_VER) && !defined(__clang__)
#   define VIDE_DLL_EXPORT __declspec(dllexport)
#else // clang or gcc
#   define VIDE_DLL_EXPORT __attribute__ ((visibility("default")))
#endif

/// Keeps a type independent helper out of line. Inlined into every template caller, it would
/// multiply optimizer work for no runtime gain. Such helpers are also template <class = void>:
/// a plain inline function is analyzed (its std container calls instantiated) in every TU
/// including the header, a template only where used; still one copy per TU
#if defined(_MSC_VER) && !defined(__clang__)
#   define VIDE_NOINLINE __declspec(noinline)
#else // clang or gcc
#   define VIDE_NOINLINE __attribute__ ((noinline))
#endif

#ifndef VIDE_FORCE_INLINE
/// Inlined even without optimization: archive plumbing that only forwards or dispatches, one stack frame less per
/// value in debug builds, and fewer symbols. Kept off every serializer<T>::serialize on purpose: a recursive type
/// would close a cycle of forced inlines, a compile error. Define it empty to debug the plumbing itself
#   if defined(_MSC_VER) && !defined(__clang__)
#       define VIDE_FORCE_INLINE __forceinline
#   else // clang or gcc
#       define VIDE_FORCE_INLINE __attribute__ ((always_inline))
#   endif
#endif // VIDE_FORCE_INLINE

#ifndef VIDE_SIZE_TYPE
/// Stored type of container sizes. Fixed width on purpose: std::size_t differs between 32 and 64 bit, the data
/// would too
#define VIDE_SIZE_TYPE std::uint32_t
#endif // VIDE_SIZE_TYPE

#ifndef VIDE_POLYMORPHIC_ID_TYPE
/// Stored type of polymorphic ids; fixed width, like VIDE_SIZE_TYPE
#define VIDE_POLYMORPHIC_ID_TYPE std::uint16_t
#endif // VIDE_POLYMORPHIC_ID_TYPE

#ifndef VIDE_SEALED_ID_TYPE
/// Stored type of sealed ids, the positions in a vide::sealed{...}; unsigned and fixed width. Bounds the length of a
/// sealed set: std::uint8_t holds 255 positions, 0 is null
#define VIDE_SEALED_ID_TYPE std::uint8_t
#endif // VIDE_SEALED_ID_TYPE

#ifndef VIDE_SMART_PTR_MAX_SIZE
/// Largest smart pointer, in bytes, the archives can track. Room for four pointers, std::shared_ptr takes two.
/// Every translation unit has to agree on it
#define VIDE_SMART_PTR_MAX_SIZE (sizeof(void*) * 4)
#endif // VIDE_SMART_PTR_MAX_SIZE

#ifndef VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER
/// Memory budget for reserving containers while loading, as a multiple of the input size; typically 1 .. 8. A
/// reasonable upper estimate of how much object memory the input can hold. Past it containers grow element wise
#define VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER 8
#endif // VIDE_RESERVE_MEMORY_BUDGET_MULTIPLIER

// =================================================================================================

#ifndef VIDE_XML_ROOT_TAG_NAME
/// Root element of XML archives
#define VIDE_XML_ROOT_TAG_NAME "root"
#endif // VIDE_XML_ROOT_TAG_NAME

#ifndef VIDE_CLASS_VERSION_TAG_NAME
/// Name of the stored class versions in text archives
#define VIDE_CLASS_VERSION_TAG_NAME "vide_class_version"
#endif // VIDE_CLASS_VERSION_TAG_NAME

#ifndef VIDE_ARCHIVE_VERSION_TAG_NAME
/// Name of the stored archive version in text archives
#define VIDE_ARCHIVE_VERSION_TAG_NAME "vide_archive_version"
#endif // VIDE_ARCHIVE_VERSION_TAG_NAME

// =================================================================================================
// Names of the member serialization functions. vide code spells them through these macros, user code by the
// names themselves

#ifndef VIDE_FUNCTION_NAME_SERIALIZE
#define VIDE_FUNCTION_NAME_SERIALIZE serialize
#endif // VIDE_FUNCTION_NAME_SERIALIZE

#ifndef VIDE_FUNCTION_NAME_LOAD
#define VIDE_FUNCTION_NAME_LOAD load
#endif // VIDE_FUNCTION_NAME_LOAD

#ifndef VIDE_FUNCTION_NAME_SAVE
#define VIDE_FUNCTION_NAME_SAVE save
#endif // VIDE_FUNCTION_NAME_SAVE

#ifndef VIDE_FUNCTION_NAME_LOAD_MINIMAL
#define VIDE_FUNCTION_NAME_LOAD_MINIMAL load_minimal
#endif // VIDE_FUNCTION_NAME_LOAD_MINIMAL

#ifndef VIDE_FUNCTION_NAME_SAVE_MINIMAL
#define VIDE_FUNCTION_NAME_SAVE_MINIMAL save_minimal
#endif // VIDE_FUNCTION_NAME_SAVE_MINIMAL

#ifndef VIDE_FUNCTION_NAME_SERIALIZE_MINIMAL
#define VIDE_FUNCTION_NAME_SERIALIZE_MINIMAL serialize_minimal
#endif // VIDE_FUNCTION_NAME_SERIALIZE_MINIMAL

// =================================================================================================

// Domain of an enum that specifies none (domains: vide/enum.hpp). By default its declared enumerators, as
// [[=vide::enumerators]]; unbounded for an enum without enumerators: enum class Handle : std::uint32_t {};

#ifndef VIDE_STRICT_ENUM_DOMAIN
/// 1: an enum without a domain fails to compile when serialized. Defaults to disabled.
#define VIDE_STRICT_ENUM_DOMAIN 0
#endif // VIDE_STRICT_ENUM_DOMAIN

#ifndef VIDE_RELAXED_ENUM_DOMAIN
/// 1: an enum without a domain is unbounded, every underlying value is valid. Defaults to disabled.
#define VIDE_RELAXED_ENUM_DOMAIN 0
#endif // VIDE_RELAXED_ENUM_DOMAIN

#if VIDE_STRICT_ENUM_DOMAIN && VIDE_RELAXED_ENUM_DOMAIN
#error "VIDE_STRICT_ENUM_DOMAIN and VIDE_RELAXED_ENUM_DOMAIN exclude each other"
#endif

#ifndef VIDE_DIAGNOSTIC_COLORS
/// Specifies whether vide's own compile errors highlight type names with ANSI color escapes. Defaults to disabled.
/// Off by default as the escapes end up in the output even when the compiler's own coloring is off: build logs,
/// CI or IDEs without ANSI support show "[[1;31mFoo[0m]" instead of a red "[Foo]".
#define VIDE_DIAGNOSTIC_COLORS 0
#endif // VIDE_DIAGNOSTIC_COLORS

// String literals on purpose: they concatenate with the surrounding message literals
#if VIDE_DIAGNOSTIC_COLORS
#   define VIDE_DIAGNOSTIC_HIGHLIGHT_BEGIN "\033[1;31m"
#   define VIDE_DIAGNOSTIC_HIGHLIGHT_END "\033[0m"
#else
#   define VIDE_DIAGNOSTIC_HIGHLIGHT_BEGIN ""
#   define VIDE_DIAGNOSTIC_HIGHLIGHT_END ""
#endif

// =================================================================================================
