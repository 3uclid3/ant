// expected-error: distinct roles

#include <ant/schema.hpp>

namespace ant { namespace {

struct parent;
struct invalid : rel<one<parent>, one<parent>>
{};

[[maybe_unused]] auto test(schema::builder& builder) -> void;

auto test(schema::builder& builder) -> void
{
    builder.define<invalid>();
}

}} // namespace ant
