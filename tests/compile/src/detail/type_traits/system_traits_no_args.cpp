// expected-error: No system parameters found

#include <ant/detail/type_traits/system_traits.hpp>

#include <ant.testing/component.hpp>
#include <ant/changeset.hpp>

namespace ant::detail { namespace {

[[maybe_unused]] auto system() -> void
{
}

static_assert(sizeof(system_traits<decltype(system)>) > 0);

}} // namespace ant::detail
