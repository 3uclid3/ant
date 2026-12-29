// expected-error: expected both distinct roles of the relationship

#include <ant/changeset.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct parenthood : rel<one<parent>, many<child>>
{};
struct unrelated;

[[maybe_unused]] auto test(changeset_of<unlink<parenthood>> cs) -> void;

auto test(changeset_of<unlink<parenthood>> cs) -> void
{
    cs.unlink<parenthood, parent, unrelated>(entity{0}, entity{1});
}

}} // namespace ant
