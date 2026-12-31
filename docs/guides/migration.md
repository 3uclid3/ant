# Migrating from `ant::change_accumulator`

Replace `ant::change_accumulator changes{db.schema()};` with
`ant::batch changes{db.schema()};`. Include `<ant/batch.hpp>` to name the
type. Change helper parameters to `ant::batch&` and ordered flush inputs
to `std::span<ant::batch>`.

Pass the batch to `db.execute(system, changes)` or `binding.invoke(changes)`.
Move direct `emplace_*` calls into systems with the corresponding typed
changeset, as in the [quick example](../../README.md#quick-example).

Use the batch only with the database that owns its schema. Once flush
returns, reuse it for the next round of work. See
[Batches and changesets](../architecture/structural-mutation.md#batches-and-changesets)
for ownership and lifetime rules.
