// expected-error: no matching function .*changeset<.*>::unset_env

#include <ant/changeset.hpp>

#include <ant.testing/component.hpp>

namespace ant { namespace {

[[maybe_unused]] auto func(changeset_of<unset_env<testing::component<0>>> cs) -> void
{
    cs.unset_env<testing::component<1>>();
}

}} // namespace ant
