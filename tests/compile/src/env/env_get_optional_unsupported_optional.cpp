// expected-error: cannot convert .*component.* to .*component[*].* in return

#include <ant/env.hpp>

namespace ant { namespace {

struct component
{};

[[maybe_unused]] auto func(env_of<component> env) -> component*
{
    return env.get<component>();
}

}} // namespace ant
