# Structural mutation

Structural mutation is collected during concurrent work and applied at an
exclusive synchronization point. Except for creating an entity identity,
changes requested through a `changeset` are deferred until `database::flush`.

## Mutation model

`changeset::create` immediately returns a valid entity identity. Creating the
identity does not place the entity in a table. The identity may be shared
immediately, but the entity has no queryable row until a deferred attachment is
applied by flush. Query visibility and invalidation are specified by
[Query lifecycle](query-lifecycle.md).

The following operations are deferred:

- destroying an entity;
- attaching or detaching a component;
- linking or unlinking a pair of entities as specified in [Relationships](relation.md);
- setting or unsetting an environment component.

Recording a deferred operation does not change database state and provides no
read-your-writes view. Deferred changes become visible only as flush applies
them. Direct mutation of an existing component value is not a structural
change; this document does not otherwise specify component access.

## Batches and changesets

Applications can use `db.make_batch()` or construct `ant::batch{db.schema()}`
directly. Both create a reusable batch tied to that database's schema.
Pass a batch to `database::execute` when the system requests a changeset.
A reusable binding takes its batch at each invocation. Supply the batches
to `database::flush` in the order in which it should consume them.

This example assumes the schema defines `position` with one `float`
field. The system records into batch 1 before batch 0, but flush consumes
batch 0 first.

```cpp
void spawn(ant::changeset_of<ant::create, ant::attach<position>> changes)
{
    auto e = changes.create();
    changes.attach<position>(e, 2.0f);
}

void populate(ant::database& db)
{
    ant::batch batches[]{db.make_batch(), db.make_batch()};
    auto bound = db.bind(&spawn);
    bound.invoke(batches[1]);
    db.execute(&spawn, batches[0]);
    db.flush(std::span{batches});

    bound.invoke(batches[0]); // Reuse the binding and the emptied batch.
    db.flush(std::span{batches});
}
```

### Ownership and borrowing

Each batch privately owns an `ant::detail::change_accumulator` that holds
pending operations and their temporary construction data. Internal code and unit
tests can record and inspect changes directly on the accumulator. The public
batch exposes neither the accumulator nor unrestricted recording operations.
During flush, `batch::consume_into` passes the accumulator by reference to
the coalescer, which reads the changes in order and clears the accumulator.

Execution and binding invocation borrow the batch for the call. For structural
mutation, the system receives a `changeset` exposing only the operations its
signature declares. Ant never injects a batch or an unrestricted recorder.
The signature cannot restrict access through captured references.

An injected changeset borrows the accumulator and database state for the
invocation. Do not retain it or its copies after the call.

The public `changeset` constructor also accepts a `detail::change_accumulator`
and a `detail::entity_registry` directly. Callers using these internal types
must supply matching objects and keep both alive for the changeset's lifetime.
The constructor does not check their association.

`batch::schema()` returns a reference to the original schema. The database
that owns it must outlive the batch. The constructor rejects temporary
schemas and the factory requires a database lvalue. Using a batch with a
different database must trigger an assertion, even if the schemas are
identical. Execution and binding invocation check this before calling the
system. Flush checks the entire span before consuming any batch.

Move construction transfers pending changes to a new batch for the same
database. The source is then empty and reusable with that database. Batches
cannot be copied or assigned. An ordered collection such as
`std::vector<ant::batch>` can grow by moving its elements.

Callers must finish each execution, binding invocation or flush before
reusing, moving or destroying the batch. This includes moves caused by
container reallocation. Ant does not track outstanding borrows.

## Coalescing

Flush consumes batches in span order and changes in recording order within
each batch. Repeating the same ordered input from the same database state
must produce the same result. Input order is independent of wall-clock time
and implies no priority among systems.

Coalescing resolves repeated or conflicting intentions with the least-work rule:

- destruction dominates every other change for the same entity;
- detachment dominates attachment of the same component on the same entity;
- unsetting an environment component dominates setting it;
- the first attachment of the same component to the same entity wins;
- the first set of the same environment component wins;
- equivalent repeated destructive changes are idempotent.

The same input order determines which competing links are accepted under
the [relationship rules](relation.md#linking).

Discarded constructors are never invoked, and their captured values never enter
database storage. Applications should not use batch order to coordinate
competing structural ownership. Ownership of a component's attachment and
detachment should normally be centralized.

Attaching a component that the entity already has replaces its value. Because
membership does not change, this replacement invokes neither an attach nor a
detach callback. Detaching a component that the entity does not have is a no-op
and invokes no callback.

The behavior of changes targeting stale or otherwise invalid entity identities
is not yet specified. Callers must not rely on any particular result for such a
request.

## Flush

`database::flush` is an exclusive synchronization point. Finish all work
using the supplied batches and all outstanding queries before flush begins.
No independent work against the database may overlap flush. Flush invalidates
previously borrowed views, including joined rows and ranges. See
[Query lifecycle](query-lifecycle.md#flush-and-invalidation).

Flush borrows the supplied batches exclusively and empties each one. Applying
a change can move its construction data into the database, so the recorded
changes cannot be replayed. Applications may access and reuse the batches
only after flush returns.

Each internal execution round proceeds in this order:

1. Environment components are unset, then set.
2. Detach callbacks run for entities scheduled for destruction.
3. Detach callbacks run for effective removals from surviving entities.
4. Entities scheduled for destruction are removed.
5. Surviving entities undergo their component-set transitions.
6. Retained relationship memberships are updated.
7. Attach callbacks run for effective additions.

Entity order within a phase is unspecified. Component order is also unspecified.
Code must not infer ordering between different entities or components from
batch order or from a current implementation's iteration order.

Flush is not a transaction and provides no rollback guarantee. Exceptions from
component construction or lifecycle callbacks are unsupported; code invoked by
flush must not throw.

## Lifecycle callbacks

An attach callback runs only for an effective absent-to-present transition. It
runs after the component exists and receives mutable access to that component.
A detach callback runs only for an effective present-to-absent transition. It
runs before the component is removed and receives const access to it.

All detach callbacks observe the entity rows, component memberships and
relationships present at the start of the round. Every entity scheduled for
destruction remains alive through both detach phases, including while
callbacks run for unrelated surviving entities. All attach callbacks observe
the resulting structure after every transition in the round. No lifecycle
callback can observe an intermediate structural state.

All callbacks use the environment established in step 1. Component
values remain live, so a callback can observe writes by earlier callbacks.
Immediate creation of entity identities still follows the mutation model above.

Callbacks registered for the same component event run in registration order.
No registration order is implied across different components or event types.

A lifecycle callback runs only when its binding is ready at the time of the
event. In particular, a binding is not ready when one of its required
environment components is absent. An unready callback is skipped; it is not
queued or retried if the binding becomes ready later in the flush.

Flush creates a separate batch for lifecycle callbacks and passes it to
each ready binding through `invoke`. Callback changesets record into this
batch without altering the current round. Flush consumes the batch for the
next round and reuses it until no changes remain.

Lifecycle callbacks must converge. A callback cycle that continually requests
effective changes can prevent flush from returning; there is currently no round
limit.

## Concurrency boundary

Applications or schedulers assign batches to workers. Core has no knowledge
of worker identities, thread pools or scheduling policy. Each batch requires
exclusive use. Separate threads may record deferred changes concurrently
into distinct batches.

The target also requires thread-safe immediate entity creation through
distinct changesets. The current implementation does not yet support
concurrent creation, even through distinct changesets.

Coalescing, application of deferred changes and lifecycle callbacks occur
only inside the exclusive flush.
