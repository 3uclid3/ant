// expected-error: incomplete type .*env_signature_traits<

#include <ant/database.hpp>

#include <ant.testing/component.hpp>

namespace ant { namespace {

[[maybe_unused]] auto invalid_env(database& db) -> void
{
    db.bind([](env<testing::component<0>>) {});
}

}} // namespace ant
