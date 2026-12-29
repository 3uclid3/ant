// expected-error: no matching function .*get<

#include <ant/inspector.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(const inspector& view) -> void;

auto test(const inspector& view) -> void
{
    (void)view.get<parent_member>(entity{});
}

}} // namespace ant
