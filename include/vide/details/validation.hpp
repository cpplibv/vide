#pragma once

#include <vide/details/throw.hpp>
#include <vide/details/utf8.hpp>

#include <cstddef>
#include <ranges>
#include <string_view>
#include <type_traits>
#include <utility>


namespace vide { // ----------------------------------------------------------------------------------------------------

struct notnull_t {
	template <typename T>
	void operator()(const T& var) const {
		// Explicit conversions count: std::optional is a range too, yet checks itself
		if constexpr (std::ranges::range<T> && !std::is_constructible_v<bool, const T&>) {
			for (const auto& item : var)
				if (!item)
					detail::throw_exception("Non-null validation failed during serialization: ranges element is null.");
		} else {
			if (!var)
				detail::throw_exception("Non-null validation failed during serialization: object is null.");
		}
	}
};

struct notnullrange_t {
	template <typename T>
	void operator()(const T& var) const {
		for (const auto& item : var)
			if (!item)
				detail::throw_exception("Non-null validation failed during serialization: ranges element is null.");
	}
};

struct notempty_t {
	template <typename T>
	void operator()(const T& var) const {
		if (var.empty())
			detail::throw_exception("Non-empty validation failed during serialization: object is empty.");
	}
};

/// Any contiguous range of single bytes: std::string, std::vector<char>, std::array<std::uint8_t, N>, ...
struct utf8_t {
	template <std::ranges::contiguous_range T>
			requires (sizeof(std::ranges::range_value_t<T>) == 1)
	void operator()(const T& var) const {
		const std::string_view text(reinterpret_cast<const char*>(std::ranges::data(var)), std::ranges::size(var));
		if (const auto valid = detail::valid_utf8_length(text); valid != text.size())
			detail::throw_invalid_utf8("UTF-8 validation failed during serialization: text is not valid UTF-8.", valid);
	}
};

struct maxsize_t {
	std::size_t limit = 0;

	template <typename T>
	void operator()(const T& var) const {
		if (var.size() > limit)
			detail::throw_exception("Max size validation failed during serialization: object size exceeds the maximum limit.");
	}
};

struct minsize_t {
	std::size_t limit = 0;

	template <typename T>
	void operator()(const T& var) const {
		if (var.size() < limit)
			detail::throw_exception("Min size validation failed during serialization: object size does not reach the minimum limit.");
	}
};

// Wrappers hold their validator as a public member: structural types, usable as reflection annotations

template <typename Base>
struct indirect_t {
	[[no_unique_address]] Base validator;

	template <typename T>
	void operator()(const T& var) const {
		if (var)
			validator(*var);
	}
};

template <typename Base>
struct each_t {
	[[no_unique_address]] Base validator;

	template <typename T>
	void operator()(const T& var) const {
		for (const auto& item : var)
			validator(item);
	}
};

// ---------------------------------------------------------------------------------------------------------------------

constexpr inline notnull_t notnull;
constexpr inline notnullrange_t notnullrange;
constexpr inline notempty_t notempty;
constexpr inline utf8_t utf8;

[[nodiscard]] constexpr maxsize_t maxsize(std::size_t limit) {
	return maxsize_t{limit};
}

[[nodiscard]] constexpr minsize_t minsize(std::size_t limit) {
	return minsize_t{limit};
}

template <typename Base>
[[nodiscard]] constexpr auto indirect(Base&& baseValidator) {
	return indirect_t<std::remove_cvref_t<Base>>{std::forward<Base>(baseValidator)};
}

template <typename Base>
[[nodiscard]] constexpr auto each(Base&& baseValidator) {
	return each_t<std::remove_cvref_t<Base>>{std::forward<Base>(baseValidator)};
}

[[nodiscard]] constexpr auto indirect_maxsize(std::size_t limit) {
	return indirect_t<maxsize_t>{maxsize_t{limit}};
}

// ---------------------------------------------------------------------------------------------------------------------

/// The validators as dependent names of every archive and proxy: ar.notnull, ar.maxsize(16), ...
struct ValidatorProviders {
	[[no_unique_address]] notnull_t notnull;
	[[no_unique_address]] notnullrange_t notnullrange;
	[[no_unique_address]] notempty_t notempty;
	[[no_unique_address]] utf8_t utf8;

	[[nodiscard]] static constexpr maxsize_t maxsize(std::size_t limit) {
		return vide::maxsize(limit);
	}

	[[nodiscard]] static constexpr minsize_t minsize(std::size_t limit) {
		return vide::minsize(limit);
	}

	template <typename Base>
	[[nodiscard]] static constexpr auto indirect(Base&& baseValidator) {
		return vide::indirect(std::forward<Base>(baseValidator));
	}

	[[nodiscard]] static constexpr auto indirect_maxsize(std::size_t limit) {
		return vide::indirect_maxsize(limit);
	}

	template <typename Base>
	[[nodiscard]] static constexpr auto each(Base&& baseValidator) {
		return vide::each(std::forward<Base>(baseValidator));
	}
};

} // namespace vide ----------------------------------------------------------------------------------------------------
