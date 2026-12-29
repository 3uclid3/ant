// expected-error: changeset_signature_traits: .*relationship.*component

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(changeset_of<unset_env<parent_member>> changes) -> void;

auto test(changeset_of<unset_env<parent_member>> changes) -> void
{
    changes.unset_env<parent_member>();
}

}} // namespace ant
