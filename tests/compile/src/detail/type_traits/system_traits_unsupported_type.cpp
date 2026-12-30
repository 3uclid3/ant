// expected-error: Invalid system parameters

#include <ant/detail/type_traits/system_traits.hpp>

#include <ant.testing/component.hpp>
#include <ant/env.hpp>

namespace ant::detail { namespace {

[[maybe_unused]] auto system(testing::component<0>) -> void
{
}

static_assert(sizeof(system_traits<decltype(system)>) > 0);

}} // namespace ant::detail
