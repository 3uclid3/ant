// expected-error: no matching function .*changeset<.*>::detach

#include <ant/changeset.hpp>

#include <ant.testing/component.hpp>

namespace ant { namespace {

[[maybe_unused]] auto func(changeset_of<create> cs) -> void
{
    cs.detach<testing::component<0>>(entity{0});
}

}} // namespace ant
