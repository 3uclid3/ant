// expected-error: no matching function .*define_component<

#include <ant/schema.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(schema::builder& builder) -> void;

auto test(schema::builder& builder) -> void
{
    builder.define_component<child_member>({});
}

}} // namespace ant
