#include <type_traits>

#include <ant.testing/component.hpp>
#include <ant/detail/query/query_layout.hpp>

namespace ant::detail { namespace {

struct first;
struct second;
struct relation : rel<one<first>, many<second>>
{};

using testing::component;
using mixed = query_signature<const component<0>*, exclude<component<1>, component<5>>, join<relation, second>, const component<2>, component<3>*, component<4>>;
static_assert(std::is_same_v<query_layout_ordered_types_t<mixed>,
                             type_list<component<2>, component<4>, component<0>, component<3>, relation_member<relation, first>>>);

using leaf = join<relation, second, int>;
using branch = join<relation, first, int, leaf>;
using signature = query_signature<int, branch, leaf>;

static_assert(query_layout_part_count_of<signature> == 4);
static_assert(query_layout_part_index_of<signature, leaf> == 3);

using separate_branches = query_signature<join<relation, first, leaf>, join<relation, second, leaf>>;
static_assert(query_layout_part_count_of<separate_branches> == 5);

[[maybe_unused]] auto sibling_views() -> void
{
    std::array<query_layout_part, 3> parts;
    query_layout_view<query_signature<int, join<relation, first, int>, leaf>> view(parts);
    auto first_view = view.sublayout<relation, first>();
    auto second_view = view.sublayout<relation, second>();
    (void)first_view;
    (void)second_view;
}

[[maybe_unused]] auto nested_views() -> void
{
    std::array<query_layout_part, 4> parts;
    query_layout_view<signature> view(parts);
    auto branch_view = view.sublayout<relation, first>();
    auto nested_view = branch_view.sublayout<relation, second>();
    auto sibling_view = view.sublayout<relation, second>();
    (void)nested_view;
    (void)sibling_view;
}

}} // namespace ant::detail
