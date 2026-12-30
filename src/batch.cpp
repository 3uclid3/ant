#include <utility>

#include <ant/batch.hpp>

namespace ant {

batch::batch(batch&& other)
    : _accumulator(std::exchange(other._accumulator, detail::change_accumulator{other._accumulator.schema()}))
{
}

batch::batch(const schema& owner)
    : _accumulator(owner)
{
}

} // namespace ant
