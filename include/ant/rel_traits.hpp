#pragma once

#include <type_traits>

#include <ant/detail/type_traits/rel_traits_impl.hpp>
#include <ant/rel.hpp>

namespace ant {

template<typename Rel>
struct rel_traits : rel_traits<detail::rel_base_of_t<Rel>>
{};

template<typename First, typename Second>
struct rel_traits<rel<First, Second>>
{
    using base = rel<First, Second>;

    struct first
    {
        using role = detail::role_of_t<First>;

        static constexpr ant::cardinality cardinality = detail::role_cardinality_of_v<First>;
    };

    struct second
    {
        using role = detail::role_of_t<Second>;

        static constexpr ant::cardinality cardinality = detail::role_cardinality_of_v<Second>;
    };

    static_assert(!std::is_same_v<typename first::role, typename second::role>, "Relationship endpoints must have distinct roles");

    template<typename Role>
    static constexpr bool has_role = std::is_same_v<Role, typename first::role> || std::is_same_v<Role, typename second::role>;

    template<typename Role>
    requires(has_role<Role>)
    using end = std::conditional_t<std::is_same_v<Role, typename first::role>, first, second>;

    template<typename Role>
    requires(has_role<Role>)
    using opposite_end = std::conditional_t<std::is_same_v<Role, typename first::role>, second, first>;
};

namespace detail {

template<typename Rel, typename FirstRole, typename SecondRole>
concept relation_role_pair = is_rel_v<Rel>
                             && rel_traits<Rel>::template has_role<FirstRole>
                             && rel_traits<Rel>::template has_role<SecondRole>
                             && !std::is_same_v<FirstRole, SecondRole>;

} // namespace detail
} // namespace ant
