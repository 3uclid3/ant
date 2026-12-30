// expected-error: deleted

#include <utility>

#include <ant/batch.hpp>

namespace ant { namespace {

[[maybe_unused]] auto replace(batch& dst, batch& src) -> void;

auto replace(batch& dst, batch& src) -> void
{
    dst = std::move(src);
}

}} // namespace ant
