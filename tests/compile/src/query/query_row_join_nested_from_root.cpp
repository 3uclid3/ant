// expected-error: no matching function .*>::join<.*nested_relationship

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
    [[maybe_unused]] auto _ = row.join<nested_relationship, child>();
}

}} // namespace ant
