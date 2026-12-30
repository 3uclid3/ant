// expected-error: Multiple changeset<> parameters found

#include <ant/detail/type_traits/system_traits.hpp>

#include <ant.testing/component.hpp>
#include <ant/changeset.hpp>

namespace ant::detail { namespace {

[[maybe_unused]] auto system(
    changeset_of<set_env<testing::component<0>>>,
    changeset_of<set_env<testing::component<1>>>) -> void
{
}

static_assert(sizeof(system_traits<decltype(system)>) > 0);

}} // namespace ant::detail
