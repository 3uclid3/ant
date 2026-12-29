// expected-error: no matching function .*unset_env<|relationship.*component

#include <utility>

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

using changes = changeset_of<unset_env<parenthood>>;
using result = decltype(std::declval<changes&>().unset_env<parenthood>());

}} // namespace ant
