#include <ant/detail/relation/relation_index.hpp>

#include <atomic>

namespace ant::detail {

auto next_relation_index() noexcept -> relation_index
{
    static std::atomic<relation_index> value = 0;
    return value.fetch_add(1, std::memory_order_relaxed);
}

} // namespace ant::detail
