#pragma once

#include <cstddef>

namespace ant {

enum class relation_end
{
    first,
    second
};

static inline constexpr std::size_t relation_end_count = static_cast<std::size_t>(relation_end::second) + 1;

} // namespace ant
