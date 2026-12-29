// expected-error: no matching function .*has<

#include <ant/inspector.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(const inspector& view) -> void;

auto test(const inspector& view) -> void
{
    (void)view.has<child_member>(entity{});
}

}} // namespace ant
