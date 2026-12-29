// expected-error: no matching function .*query_row<.*>::has<

#include <ant/query.hpp>

namespace ant { namespace {

struct component
{};

struct other_component
{};

[[maybe_unused]] auto func(query_of<other_component*>::row_type row) -> bool
{
    return row.has<component>();
}

}} // namespace ant
