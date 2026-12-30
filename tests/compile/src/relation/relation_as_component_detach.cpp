// expected-error: no matching function .*detach<|relationship.*component

#include <utility>

#include <ant/changeset.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

using changes = changeset_of<detach<parenthood>>;
using result = decltype(std::declval<changes&>().detach<parenthood>(entity{}));

}} // namespace ant
