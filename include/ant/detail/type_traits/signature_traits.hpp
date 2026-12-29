#pragma once

#include <type_traits>

#include <ant/detail/type_traits/rel_traits_impl.hpp>
#include <ant/type_list.hpp>

namespace ant::detail {

template<typename List>
inline constexpr bool is_component_list_v = false;

template<typename... T>
inline constexpr bool is_component_list_v<type_list<T...>> = (component_type<T> && ...);

template<typename T>
struct is_required : std::true_type
{};

template<typename T>
struct is_required<const T*> : std::false_type
{};

template<typename T>
struct is_required<T*> : std::false_type
{};

template<typename T>
struct is_optional : std::false_type
{};

template<typename T>
struct is_optional<const T*> : std::true_type
{};

template<typename T>
struct is_optional<T*> : std::true_type
{};

template<typename T>
struct is_read : std::false_type
{};

template<typename T>
struct is_read<const T> : std::true_type
{};

template<typename T>
struct is_read<const T*> : std::true_type
{};

template<typename T>
struct is_write : std::negation<is_read<T>>
{};

} // namespace ant::detail
