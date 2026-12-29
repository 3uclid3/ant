// expected-error: no matching function .*emplace_detach<

#include <ant/change_accumulator.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(change_accumulator& changes) -> void;

auto test(change_accumulator& changes) -> void
{
    changes.emplace_detach<child_member>(entity{});
}

}} // namespace ant
