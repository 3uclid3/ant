// expected-error: no matching function .*query_row<.*>::has<

#include <ant/query.hpp>

namespace ant { namespace {

struct component
{};

[[maybe_unused]] auto func(query_of<component>::row_type row) -> bool
{
    return row.has<component>();
}

}} // namespace ant
