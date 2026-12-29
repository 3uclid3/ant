// expected-error: no matching function .*changeset<.*>::destroy

#include <ant/changeset.hpp>

namespace ant { namespace {

[[maybe_unused]] auto func(changeset_of<create> cs) -> void
{
    cs.destroy(entity{0});
}

}} // namespace ant
