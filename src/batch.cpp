#include <utility>

#include <ant/batch.hpp>
#include <ant/detail/changeset/change_coalescer.hpp>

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

auto batch::consume_into(detail::change_coalescer& coalescer) -> bool
{
    if (_accumulator.empty())
    {
        return false;
    }

    coalescer.consume(_accumulator);
    return true;
}

} // namespace ant
