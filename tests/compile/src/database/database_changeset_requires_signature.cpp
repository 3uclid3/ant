// expected-error: incomplete type .*changeset_signature_traits<

#include <ant/database.hpp>

namespace ant { namespace {

[[maybe_unused]] auto invalid_changeset(database& db) -> void
{
    db.bind([](changeset<create>) {});
}

}} // namespace ant
