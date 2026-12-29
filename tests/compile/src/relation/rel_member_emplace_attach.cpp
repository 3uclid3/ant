// expected-error: no matching function .*emplace_attach<

#include <ant/change_accumulator.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(change_accumulator& changes) -> void;

auto test(change_accumulator& changes) -> void
{
    changes.emplace_attach<parent_member>(entity{});
}

}} // namespace ant
