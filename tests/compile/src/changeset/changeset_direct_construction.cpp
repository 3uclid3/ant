// expected-error: private

#include <ant/changeset.hpp>

namespace ant { namespace {

[[maybe_unused]] auto construct(detail::change_accumulator& changes, detail::entity_registry& entities) -> void;

auto construct(detail::change_accumulator& changes, detail::entity_registry& entities) -> void
{
    changeset_of<create> cs{changes, entities};
}

}} // namespace ant
