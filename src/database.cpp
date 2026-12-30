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

auto database::make_batch() & noexcept -> batch
{
    return batch{schema()};
}

auto database::flush(std::span<batch> batches) -> void
{
    ANT_ASSERT(std::ranges::all_of(batches, [this](const batch& changes) {
                   return &changes.schema() == &schema();
               }),
               "batch belongs to another database");

    detail::change_coalescer coalescer(_store.schema, _store.entities, _store.catalog);
    for (batch& changes : batches)
    {
        changes.consume_into(coalescer);
    }

    detail::change_executor executor(_store, _lifecycle);
    auto lifecycle_batch = make_batch();

    do
    {
        detail::coalesced_changes changes = coalescer.coalesce();
        executor.execute(changes, lifecycle_batch);
    } while (lifecycle_batch.consume_into(coalescer));
}

} // namespace ant
