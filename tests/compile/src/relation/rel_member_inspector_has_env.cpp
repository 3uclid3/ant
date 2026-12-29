// expected-error: no matching function .*has_env<

#include <ant/inspector.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(const inspector& view) -> void;

auto test(const inspector& view) -> void
{
    (void)view.has_env<parent_member>();
}

}} // namespace ant
