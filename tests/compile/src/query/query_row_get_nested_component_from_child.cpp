// expected-error: no matching function .*query_row<.*>::get<.*leaf_component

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

using signature = query_signature<root_component, join<relationship, child, child_component, join<nested_relationship, child, leaf_component>>>;

[[maybe_unused]] auto test_join(query_row<signature> row) -> void;

auto test_join(query_row<signature> row) -> void
{
    auto children = row.join<relationship, child>();
    auto child_row = *children.begin();
    [[maybe_unused]] auto _ = child_row.get<leaf_component>();
}

}} // namespace ant
