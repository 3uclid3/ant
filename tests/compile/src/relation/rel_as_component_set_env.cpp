// expected-error: no matching function .*set_env<|relationship.*component

#include <utility>

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

using changes = changeset_of<set_env<parenthood>>;
using result = decltype(std::declval<changes&>().set_env<parenthood>());

}} // namespace ant
