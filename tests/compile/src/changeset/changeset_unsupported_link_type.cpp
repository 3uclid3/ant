// expected-error: no matching function .*changeset<.*>::link

#include <ant/changeset.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};
struct other : parenthood
{};

[[maybe_unused]] auto test(changeset_of<link<parenthood>> cs) -> void;

auto test(changeset_of<link<parenthood>> cs) -> void
{
    cs.link<other, parent, child>(entity{0}, entity{1});
}

}} // namespace ant
