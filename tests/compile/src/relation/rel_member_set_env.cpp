// expected-error: changeset_signature_traits: .*relationship.*component

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(changeset_of<set_env<child_member>> changes) -> void;

auto test(changeset_of<set_env<child_member>> changes) -> void
{
    changes.set_env<child_member>();
}

}} // namespace ant
