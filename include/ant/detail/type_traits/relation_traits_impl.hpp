#pragma once

#include <cstddef>
#include <meta>
#include <type_traits>

#include <ant/rel.hpp>

namespace ant::detail {

// determine the role of a type
template<typename T>
struct role_of;

template<typename Role>
struct role_of<one<Role>>
{
    using type = Role;
};

template<typename Role>
struct role_of<many<Role>>
{
    using type = Role;
};

template<typename T>
using role_of_t = typename role_of<T>::type;

// determine the cardinality of a role
template<typename T>
struct role_cardinality_of;

template<typename Role>
struct role_cardinality_of<one<Role>>
{
    static constexpr cardinality value = cardinality::one;
};

template<typename Role>
struct role_cardinality_of<many<Role>>
{
    static constexpr cardinality value = cardinality::many;
};

template<typename T>
constexpr cardinality role_cardinality_of_v = role_cardinality_of<T>::value;

struct relation_bases
{
    std::meta::info type = ^^std::nullptr_t;
    std::size_t count = 0;
};

consteval auto find_relation_bases(std::meta::info type) -> relation_bases;

consteval auto find_relation_bases(std::meta::info type) -> relation_bases
{
    if (std::meta::has_template_arguments(type) && std::meta::template_of(type) == ^^rel)
    {
        return {type, 1};
    }

    relation_bases result;
    for (auto base : std::meta::bases_of(type, std::meta::access_context::unchecked()))
    {
        const auto inherited = find_relation_bases(std::meta::type_of(base));
        if (inherited.count != 0)
        {
            result.type = inherited.type;
            result.count += inherited.count;
        }
    }
    return result;
}

template<typename T>
struct relation_base_of_impl
{
    static constexpr auto bases = std::is_class_v<T> ? find_relation_bases(^^T) : relation_bases{};
    static_assert(bases.count <= 1, "A relationship must inherit from exactly one ant::rel");
    using type = [:bases.type:];
};

template<typename T>
struct relation_base_of
{
    using type = typename relation_base_of_impl<T>::type;

    static_assert(!std::is_same_v<type, std::nullptr_t>, "T is not a relation");
};

template<typename T>
using relation_base_of_t = typename relation_base_of<T>::type;

// determine if a type is a relation
template<typename T>
struct is_relation : std::bool_constant<
                         !std::is_same_v<typename relation_base_of_impl<T>::type, std::nullptr_t>
                         && !std::is_same_v<T, typename relation_base_of_impl<T>::type>>
{};

template<typename T>
constexpr bool is_relation_v = is_relation<T>::value;

} // namespace ant::detail
