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

struct rel_bases
{
    std::meta::info type = ^^std::nullptr_t;
    std::size_t count = 0;
};

consteval auto find_rel_bases(std::meta::info type) -> rel_bases;

consteval auto find_rel_bases(std::meta::info type) -> rel_bases
{
    if (std::meta::has_template_arguments(type) && std::meta::template_of(type) == ^^rel)
    {
        return {type, 1};
    }

    rel_bases result;
    for (auto base : std::meta::bases_of(type, std::meta::access_context::unchecked()))
    {
        const auto inherited = find_rel_bases(std::meta::type_of(base));
        if (inherited.count != 0)
        {
            result.type = inherited.type;
            result.count += inherited.count;
        }
    }
    return result;
}

template<typename T>
struct rel_base_of_impl
{
    static constexpr auto bases = std::is_class_v<T> ? find_rel_bases(^^T) : rel_bases{};
    static_assert(bases.count <= 1, "A relationship must inherit from exactly one rel");
    using type = [:bases.type:];
};

template<typename T>
struct rel_base_of
{
    using type = typename rel_base_of_impl<T>::type;

    static_assert(!std::is_same_v<type, std::nullptr_t>, "T is not a relation");
};

template<typename T>
using rel_base_of_t = typename rel_base_of<T>::type;

// determine if a type is a relation
template<typename T>
struct is_rel : std::bool_constant<
                    !std::is_same_v<typename rel_base_of_impl<T>::type, std::nullptr_t>
                    && !std::is_same_v<T, typename rel_base_of_impl<T>::type>>
{};

template<typename T>
constexpr bool is_rel_v = is_rel<T>::value;

template<typename Rel, typename Role>
struct rel_member;

template<typename T>
inline constexpr bool is_rel_member_v = false;

template<typename Rel, typename Role>
inline constexpr bool is_rel_member_v<rel_member<Rel, Role>> = true;

// Storage indexes hidden memberships alongside application components.
template<typename T>
concept storage_component_type = !is_rel_v<std::remove_cvref_t<T>>;

template<typename T>
concept component_type = storage_component_type<T> && !is_rel_member_v<std::remove_cvref_t<T>>;

} // namespace ant::detail
