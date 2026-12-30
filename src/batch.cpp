#include <utility>

#include <ant/batch.hpp>

namespace ant {

batch::batch(batch&& other) noexcept
    : _accumulator(std::exchange(other._accumulator, detail::change_accumulator{other._accumulator.schema()}))
{
}

batch::batch(const schema& owner) noexcept
    : _accumulator(owner)
{
}

} // namespace ant
