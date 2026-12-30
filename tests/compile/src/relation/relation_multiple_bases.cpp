// expected-error: exactly one.*rel

#include <ant/schema.hpp>

namespace ant { namespace {

struct parent;
struct child;
struct invalid : rel<one<parent>, many<child>>, rel<one<child>, many<parent>>
{};

[[maybe_unused]] auto test(schema::builder& builder) -> void;

auto test(schema::builder& builder) -> void
{
    builder.define<invalid>();
}

}} // namespace ant
