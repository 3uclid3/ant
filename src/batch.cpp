#include <utility>

#include <ant/batch.hpp>

namespace ant {

batch::batch(const ant::schema& owner) noexcept
    : _accumulator(owner)
{
}

batch::batch(batch&& other) noexcept
    : _accumulator(std::exchange(other._accumulator, detail::change_accumulator{other.schema()}))
{
}

auto batch::schema() const noexcept -> const ant::schema&
{
    return _accumulator.schema();
}

} // namespace ant
