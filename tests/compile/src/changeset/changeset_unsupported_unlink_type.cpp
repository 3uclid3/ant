// expected-error: no matching function .*changeset<.*>::unlink

#include <ant/changeset.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};
struct other : parenthood
{};

[[maybe_unused]] auto test(changeset_of<unlink<parenthood>> cs) -> void;

auto test(changeset_of<unlink<parenthood>> cs) -> void
{
    cs.unlink<other, parent, child>(entity{0}, entity{1});
}

}} // namespace ant
