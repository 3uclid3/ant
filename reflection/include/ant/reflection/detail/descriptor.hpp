#pragma once

#include <array>
#include <meta>
#include <type_traits>
#include <typeinfo>
#include <utility>

#include <ant/reflection/detail/members.hpp>
#include <ant/reflection/detail/type_name.hpp>
#include <ant/reflection/field.hpp>

namespace ant::reflection::detail {

template<typename T, std::meta::info Member>
consteval auto make_field() -> field;

template<typename T>
consteval auto make_fields();

template<typename T>
inline constexpr auto fields = make_fields<T>();

template<typename T>
inline constexpr type descriptor{type_name(^^T), std::meta::display_string_of(^^T), sizeof(T), alignof(T), fields<T>};

template<typename T, std::meta::info Member>
consteval auto make_field() -> field
{
    using member_type = [:std::meta::type_of(Member):];
    constexpr auto read = [](auto parent) {
        const auto* owner = parent.template try_as<T>();
        if (!owner)
        {
            throw std::bad_cast{};
        }
        return decltype(parent){owner->[:Member:]};
    };
    return field{std::meta::identifier_of(Member), descriptor<std::remove_cv_t<member_type>>, read};
}

template<typename T>
consteval auto make_fields()
{
    static constexpr auto selected = std::define_static_array(members<T>());
    return []<std::size_t... I>(std::index_sequence<I...>) {
        return std::array<field, sizeof...(I)>{make_field<T, selected[I]>()...};
    }(std::make_index_sequence<selected.size()>{});
}

} // namespace ant::reflection::detail
