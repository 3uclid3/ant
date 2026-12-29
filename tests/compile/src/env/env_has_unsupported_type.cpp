// expected-error: no matching function .*env<.*>::has<

#include <ant/env.hpp>

namespace ant { namespace {

struct component
{};

struct other_component
{};

[[maybe_unused]] auto func(env_of<other_component*> env) -> bool
{
    return env.has<component>();
}

}} // namespace ant
