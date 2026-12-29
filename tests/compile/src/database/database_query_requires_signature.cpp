// expected-error: incomplete type .*query_signature_traits<

#include <ant/database.hpp>

#include <ant.testing/component.hpp>

namespace ant { namespace {

[[maybe_unused]] auto invalid_query(database& db) -> void
{
    db.bind([](query<testing::component<0>>) {});
}

}} // namespace ant
