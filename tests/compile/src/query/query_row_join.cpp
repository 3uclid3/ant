#include <ranges>

#include <ant/query.hpp>

namespace ant { namespace {

struct root_component
{};

struct child_component
{};

struct leaf_component
{};

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};

struct nested_relationship : rel<one<parent>, many<child>>
{};

using unfiltered = query_of<join<relationship, child>>;
static_assert(std::ranges::input_range<unfiltered>);
static_assert(std::ranges::input_range<query_join_type_of<unfiltered::signature, relationship, child>>);

using single_signature = query_signature<child_component, join<relationship, parent, const root_component>>;
using many_signature = query_signature<root_component, join<relationship, child, const child_component>>;
using nested_many_signature = query_signature<root_component, join<relationship, child, child_component, join<nested_relationship, child, const leaf_component>>>;
using nested_single_signature = query_signature<child_component, join<relationship, parent, root_component, join<nested_relationship, parent, const leaf_component>>>;

[[maybe_unused]] auto join_one(query_row<single_signature> row) -> query_row<query_signature<const root_component>>;
[[maybe_unused]] auto join_many(query_row<many_signature> row) -> query_rows<query_signature<const child_component>>;
[[maybe_unused]] auto join_nested_many(query_row<nested_many_signature> row) -> query_rows<query_signature<const leaf_component>>;
[[maybe_unused]] auto join_nested_one(query_row<nested_single_signature> row) -> query_row<query_signature<const leaf_component>>;

auto join_one(query_row<single_signature> row) -> query_row<query_signature<const root_component>>
{
    return row.join<relationship, parent>();
}

auto join_many(query_row<many_signature> row) -> query_rows<query_signature<const child_component>>
{
    return row.join<relationship, child>();
}

auto join_nested_many(query_row<nested_many_signature> row) -> query_rows<query_signature<const leaf_component>>
{
    auto children = row.join<relationship, child>();
    auto child_row = *children.begin();
    return child_row.join<nested_relationship, child>();
}

auto join_nested_one(query_row<nested_single_signature> row) -> query_row<query_signature<const leaf_component>>
{
    auto parent_row = row.join<relationship, parent>();
    return parent_row.join<nested_relationship, parent>();
}

}} // namespace ant
