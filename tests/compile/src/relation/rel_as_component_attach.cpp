// expected-error: no matching function .*attach<|relationship.*component

#include <utility>

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

using changes = changeset_of<attach<parenthood>>;
using result = decltype(std::declval<changes&>().attach<parenthood>(entity{}));

}} // namespace ant
