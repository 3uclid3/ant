#pragma once

#include <algorithm>
#include <type_traits>

#include <ant.testing/detail/scene/description.hpp>
#include <ant.testing/scene_text.hpp>
#include <ant/rel.hpp>
#include <ant/relation_traits.hpp>

namespace ant::testing::detail::scene {

template<scene_text Text, word Name>
consteval auto spelling();

template<scene_text Text, word Name>
consteval auto spelling()
{
    scene_text<Name.length> name;
    std::ranges::copy(Name.view(Text), name.data.begin());
    return name;
}

template<scene_text Name>
struct role
{};

template<scene_text Text, endpoint End>
using end_type = std::conditional_t<End.count == cardinality::one, one<role<spelling<Text, End.role>()>>, many<role<spelling<Text, End.role>()>>>;

template<scene_text Name, typename First, typename Second>
struct relation_type : rel<First, Second>
{
    using first_role = typename relation_traits<rel<First, Second>>::first::role;
    using second_role = typename relation_traits<rel<First, Second>>::second::role;
};

template<scene_text Text, declaration Decl>
using generated_relation = relation_type<spelling<Text, Decl.name>(), end_type<Text, Decl.first>, end_type<Text, Decl.second>>;

} // namespace ant::testing::detail::scene
