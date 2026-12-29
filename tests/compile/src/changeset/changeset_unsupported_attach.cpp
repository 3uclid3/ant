// expected-error: no matching function .*changeset<.*>::attach

#include <ant/changeset.hpp>

#include <ant.testing/component.hpp>

namespace ant { namespace {

[[maybe_unused]] auto func(changeset_of<create> cs) -> void
{
    cs.attach<testing::component<0>>(entity{0});
}

}} // namespace ant
