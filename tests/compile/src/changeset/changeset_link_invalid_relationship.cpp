// expected-error: changeset_signature_traits: link and unlink require relationship types

#include <ant/changeset.hpp>

namespace ant { namespace {

struct parent;
struct child;

[[maybe_unused]] auto test(changeset_of<link<int>> cs) -> void;

auto test(changeset_of<link<int>> cs) -> void
{
    cs.link<int, parent, child>(entity{0}, entity{1});
}

}} // namespace ant
