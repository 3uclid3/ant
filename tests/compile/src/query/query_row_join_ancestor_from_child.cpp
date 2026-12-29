// expected-error: no matching function .*>::join<.*relationship, .*child

#include <ant/query.hpp>

namespace ant { namespace {

struct root_component
{};

struct child_component
{};

struct parent;
struct child;
struct relationship : rel<one<parent>, many<child>>
{};

using signature = query_signature<root_component, join<relationship, child, child_component>>;

[[maybe_unused]] auto test_join(query_row<signature> row) -> void;

auto test_join(query_row<signature> row) -> void
{
    auto children = row.join<relationship, child>();
    auto child_row = *children.begin();
    [[maybe_unused]] auto _ = child_row.join<relationship, child>();
}

}} // namespace ant
