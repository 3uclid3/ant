#pragma once

#include <cstdint>

namespace ant::detail {

using relation_index = std::uint32_t;

[[nodiscard]] auto next_relation_index() noexcept -> relation_index;

} // namespace ant::detail
