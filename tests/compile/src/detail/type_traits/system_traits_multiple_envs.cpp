// expected-error: Multiple env<> parameters found

#include <ant/detail/type_traits/system_traits.hpp>

#include <ant.testing/component.hpp>
#include <ant/env.hpp>

namespace ant::detail { namespace {

[[maybe_unused]] auto system(
    env_of<testing::component<0>*>,
    env_of<testing::component<1>>) -> void
{
}

static_assert(sizeof(system_traits<decltype(system)>) > 0);

}} // namespace ant::detail
