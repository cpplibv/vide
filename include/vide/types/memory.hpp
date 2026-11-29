#pragma once

#include <vide/access.hpp>
#include <vide/details/util.hpp>
#include <vide/serializer.hpp>
#include <vide/smart_ptr_tag.hpp>
#include <vide/smart_ptr_traits.hpp>

#include <cstdint>
#include <memory>
#include <type_traits>


namespace vide { // --------------------------------------------------------------------------------

template <class T>
		requires (!std::is_polymorphic_v<T>)
struct serializer<std::shared_ptr<T>> {
	template <class Archive>
	static void serialize(Archive& ar, std::shared_ptr<T>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			if (!var) {
				ar.nvp("ref", std::uint32_t{0});
				return;
			}

			const auto* objectAddress = var.get();
			const auto [stored, ref, new_] = ar.registerSmartPointer(objectAddress);
			ar.nvp("ref", ref);
			if (new_) {
				stored.assign(var);
				ar.nvp("data", *objectAddress);
			}

		} else { // Archive::is_input ---
			std::uint32_t ref;
			ar.nvp("ref", ref);
			if (ref == 0) {
				var = nullptr;
				return;
			}

			const auto [stored, new_] = ar.registerSmartPointer(ref);
			if (new_) {
				auto ptr = smart_ptr_traits<std::shared_ptr<T>>::make();
				auto* objectAddress = ptr.get();
				stored.assign(ptr, util::object_type<T>, &type_tag_std_shared_ptr);
				var = std::move(ptr);
				ar.nvp("data", *objectAddress);
				return;
			}

			stored.checkLoaded(ref, util::object_type<T>, type_tag_std_shared_ptr);
			stored.copyTo(&var);
		}
	}
};

// -------------------------------------------------------------------------------------------------

template <class T, class D>
		requires (!std::is_polymorphic_v<T>)
struct serializer<std::unique_ptr<T, D>> {
	template <class Archive>
	static void serialize(Archive& ar, std::unique_ptr<T, D>& var, std::uint32_t) {
		if constexpr (std::is_array_v<T>) {
			static_assert(false, detail::unique_ptr_array_message<T, D>());
		} else if constexpr (Archive::is_output) {
			// One bool of metadata: whether the pointer is null
			ar.nvp("valid", var != nullptr);
			if (var == nullptr)
				return;

			ar.nvp("data", *var);

		} else if constexpr (!detail::loadable_deleter<T, D>) { // Archive::is_input ---
			static_assert(false, detail::custom_deleter_load_message<T, D>());
		} else {
			bool valid;
			ar.nvp("valid", valid);

			if (!valid) {
				var = nullptr;
				return;
			}

			using NonConstT = std::remove_const_t<T>;
			std::unique_ptr<NonConstT, D> ptr(::vide::access::construct<NonConstT>());
			ar.nvp("data", *ptr);
			var = std::move(ptr);
		}
	}
};

// -------------------------------------------------------------------------------------------------

/// Stored as the std::shared_ptr it points to, for both polymorphic and non-polymorphic types
template <class T>
struct serializer<std::weak_ptr<T>> {
	static constexpr bool minimal = true;

	template <class Archive>
	static void serialize(Archive& ar, std::weak_ptr<T>& var, std::uint32_t) {
		if constexpr (Archive::is_output) {
			ar(var.lock());

		} else { // Archive::is_input ---
			std::shared_ptr<T> value;
			ar(value);
			var = std::move(value);
		}
	}
};

} // namespace vide --------------------------------------------------------------------------------
