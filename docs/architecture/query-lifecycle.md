# Query lifecycle

## Compilation

A query must require at least one component. A [join](relation.md#query-joins)
requires a hidden membership component, so a query can select entities by
relationship alone.

The database prepares each query argument before invoking a system.

- `database::execute` prepares queries for that call.
- `database::bind` creates a reusable binding. On each invocation, the binding
  checks the catalog and recompiles its cached queries if the catalog has grown.

Internally, a `detail::compiled_query` stores matching tables and component
column mappings for one database. Queries read live rows in those tables.
A compiled query can see changes within selected tables without recompilation,
but it omits newly created tables until recompiled. Constructing a query view
alone does not refresh the table selection.

## Use and lifetime

Keep the database alive for the lifetime of its bindings. A system borrows
its queries for the duration of the invocation. Use rows, joined ranges,
iterators and component references within that invocation. For repeated use,
retain the binding and invoke it again to obtain fresh views.

`query::row(entity)` returns an empty optional when the entity is absent from
the selected tables or fails a required join. An `entity` value alone does
not imply a queryable row.

## Flush and invalidation

Queries acquired before `database::flush` must finish before it begins.
No independent work against the database may overlap flush.

During flush, lifecycle bindings may supply fresh queries scoped to the
callback invocation. Detach callbacks query the structure at the start of
the round. Attach callbacks query the completed structure for that round.
See [Lifecycle callbacks](structural-mutation.md#lifecycle-callbacks).
All borrowed rows, ranges, iterators and component references from a
callback must be released before it returns.

Flush invalidates previously borrowed views. To look up the same entity
after flush, keep its `entity` handle and call `row` on a fresh query.
Recompiling or replacing the underlying compiled query also invalidates
its views.
