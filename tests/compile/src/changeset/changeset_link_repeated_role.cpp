// expected-error: expected both distinct roles of the relationship

#include <ant/changeset.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};

[[maybe_unused]] auto test(changeset_of<link<parenthood>> cs) -> void;

auto test(changeset_of<link<parenthood>> cs) -> void
{
    cs.link<parenthood, child, child>(entity{0}, entity{1});
}

}} // namespace ant
