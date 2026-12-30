#include <ant/database.hpp>

#include <algorithm>

#include <ant/detail/changeset/change_coalescer.hpp>
#include <ant/detail/changeset/change_executor.hpp>
#include <ant/detail/core/assert.hpp>

namespace ant {

database::database(ant::schema schema)
    : _store(std::move(schema))
{
}

auto database::make_batch() -> batch
{
    return batch{schema()};
}

auto database::flush(std::span<batch> batches) -> void
{
    ANT_ASSERT(std::ranges::all_of(batches, [this](const batch& changes) {
                   return &changes._accumulator.schema() == &schema();
               }),
               "batch belongs to another database");

    detail::change_coalescer coalescer(_store.schema, _store.entities, _store.catalog);
    for (batch& changes : batches)
    {
        coalescer.consume(changes._accumulator);
    }
    execute_rounds(coalescer);
}

auto database::flush(std::span<change_accumulator> accumulators) -> void
{
    // Validate the entire batch before consuming any pending constructors.
    ANT_ASSERT(std::ranges::all_of(accumulators, [this](const change_accumulator& accumulator) {
                   return &accumulator.schema() == &schema();
               }),
               "accumulator belongs to another database");

    detail::change_coalescer coalescer(_store.schema, _store.entities, _store.catalog);

    for (change_accumulator& accumulator : accumulators)
    {
        coalescer.consume(accumulator);
    }

    execute_rounds(coalescer);
}

auto database::execute_rounds(detail::change_coalescer& coalescer) -> void
{
    detail::change_executor executor(_store, _lifecycle);
    detail::change_accumulator lifecycle_accumulator(_store.schema);

    while (true)
    {
        detail::coalesced_changes changes = coalescer.coalesce();
        executor.execute(changes, lifecycle_accumulator);

        if (lifecycle_accumulator.empty())
        {
            break;
        }

        coalescer.consume(lifecycle_accumulator);
    }
}

} // namespace ant
