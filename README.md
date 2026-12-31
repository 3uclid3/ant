# ant

[![Build](https://github.com/3uclid3/ant/actions/workflows/build.yml/badge.svg)](https://github.com/3uclid3/ant/actions/workflows/build.yml)
[![codecov](https://codecov.io/gh/3uclid3/ant/graph/badge.svg?token=PP05M010VK)](https://codecov.io/gh/3uclid3/ant)

A database-oriented Entity Component System framework for C++.

`ant` models your game or simulation world the way a database models data: entities are rows, components are columns, and the catalog is your schema-aware store. This makes queries, mutations, and change tracking feel natural rather than bolted on.

> **API is unstable and actively evolving.**

## Requirements

- GCC 16+ with C++26 reflection support (`-freflection`)
- CMake 3.30+

## Getting Started

### FetchContent

```cmake
include(FetchContent)

FetchContent_Declare(
    ant
    GIT_REPOSITORY https://github.com/3uclid3/ant.git
    GIT_TAG        main
)

FetchContent_MakeAvailable(ant)

target_link_libraries(your_target PRIVATE ant::ant)
```

### Scheduler

Scheduling support is provided by the optional `ant::scheduler` extension. It links core `ant` transitively.
Enable it before making `ant` available:

```cmake
set(ANT_BUILD_SCHEDULER ON)
FetchContent_MakeAvailable(ant)

target_link_libraries(your_target PRIVATE ant::scheduler)
```

```cpp
#include <ant/scheduler.hpp>
```

Use `scheduler::stage` to obtain a stage handle and `stage_handle::add` to
obtain a system handle. Both borrow the issuing scheduler. Keep the database
alive while using the scheduler and discard existing handles before moving
or destroying the scheduler.

`system_handle::after` accepts only systems in the same stage of the same
schedule and scheduler. A mismatch triggers an assertion when enabled and
leaves the dependency graph unchanged.

### Quick Example

Create a database from a schema, record changes in a batch, then
flush them before querying the new entity. The system below updates every
position that has a velocity. The pointer in the query makes velocity optional.

```cpp
#include <iostream>
#include <span>

#include <ant/database.hpp>

struct position { float x; };
struct velocity { float x; };

int main()
{
    ant::schema::builder schema;
    schema.define<position>().define<velocity>();
    ant::database db{schema.build()};
    ant::batch changes{db.schema()};

    using spawn = ant::changeset_of<ant::create, ant::attach<position, velocity>>;
    db.execute([](spawn cs) {
        auto e = cs.create();
        cs.attach<position>(e, 2.0f);
        cs.attach<velocity>(e, 5.0f);
    }, changes);
    db.flush(std::span{&changes, 1});

    db.execute([](ant::query_of<position, const velocity*> movers) {
        for (auto row : movers)
        {
            auto& pos = row.get<position>();
            if (const auto* vel = row.get<velocity>())
            {
                pos.x += vel->x;
            }
            std::cout << pos.x << '\n'; // 7
        }
    });
}
```

Pass a named system or a temporary callable to `db.execute` to run it once
and forward its result. Supply a batch when the system takes a changeset.
For repeated calls, `auto bound = db.bind(system);` stores a copy of the
system and caches its queries. Use `db.bind(std::move(system))` to transfer
move-only state. Check `bound.is_ready()` for required environment values
and call `bound.invoke(changes)` with a batch from the same database.
Declare environment access with an `ant::env_of<...>` parameter so the
database can supply it at invocation.

### Relationships

A relationship declares two roles. Here each child has at most one parent,
and a parent can have many children. A join names the role to visit, so
joining `child` selects parents and gives each parent a range of children.

```cpp
#include <iostream>
#include <span>

#include <ant/database.hpp>

struct parent;
struct child;
struct parenthood : ant::rel<ant::one<parent>, ant::many<child>> {};
struct age { int years; };

static_assert(ant::relation<parenthood>);
static_assert(ant::component<age>);

int main()
{
    ant::schema::builder schema;
    schema.define<parenthood>().define<age>();
    ant::database db{schema.build()};
    ant::batch changes{db.schema()};

    using setup = ant::changeset_of<ant::create, ant::attach<age>, ant::link<parenthood>>;
    db.execute([](setup cs) {
        auto p = cs.create();
        auto c = cs.create();
        cs.attach<age>(c, 8);
        cs.link<parenthood, parent, child>(p, c);
    }, changes);
    db.flush(std::span{&changes, 1});

    using families = ant::query_of<ant::join<parenthood, child, const age>>;
    db.execute([](families parents) {
        for (auto family : parents)
        {
            for (auto member : family.join<parenthood, child>())
            {
                std::cout << member.get<age>().years << '\n'; // 8
            }
        }
    });
}
```

Only parents with at least one child carrying `age` match this query.
The reverse join, `ant::join<parenthood, parent>`, gives each matching
child a single parent row.

For generic code, include `<ant/concepts.hpp>` and use `template<ant::component T>`
or `template<ant::relation T>`. Both concepts ignore cv-qualifiers and references.
`ant::relation` recognizes types derived directly or indirectly from `ant::rel`.
`ant::component` excludes those types. It does not check whether a type can
be stored or has been registered in a schema.

Use `ant::relation_traits<parenthood>` from `<ant/relation_traits.hpp>` to
inspect the roles and cardinalities. The declaration syntax in `<ant/rel.hpp>`
stays the same.

### Schema extensions

Use `ant::schema::configure().extend<Extension>(args...)` to construct an
extension before defining any types. Each extension provides a
`define<T>()` hook. For example, this extension writes component indices
to a vector owned by the application.

```cpp
#include <vector>

#include <ant/schema.hpp>

struct collect_components
{
    std::vector<ant::component_index>& indices;

    template<typename T>
    auto define() -> void;
};

template<typename T>
auto collect_components::define() -> void
{
    if constexpr (ant::component<T>)
    {
        indices.push_back(ant::component_indexer::get<T>());
    }
}

std::vector<ant::component_index> indices;
auto types = ant::schema::configure()
    .extend<collect_components>(indices)
    .define<position>()
    .define<velocity>()
    .build();
```

The first definition closes registration. To define types in separate
statements, call `begin()` explicitly instead.

```cpp
std::vector<ant::component_index> indices;
auto builder = ant::schema::configure().extend<collect_components>(indices).begin();
builder.define_component<position>({.stride_per_block = 16});
builder.define<velocity>();
auto types = builder.build();
```

Chain `extend<Extension>()` calls in callback order. The configuration owns
each extension by value and passes ownership to the builder. Use
`std::move(config).begin()` for a named configuration with move-only
extensions. The finished schema stores no extensions. Keep any referenced
objects, such as `indices` above, alive while the extensions use them.

Each successful definition calls `define<T>()` once per extension, including
when using `define_component` or `define_relation` with options. A relationship
reports only its public relation type.

An extension can also provide `void finalize(const ant::schema&)`. Once the
schema is complete, `build()` calls these hooks once in registration order,
even for an empty schema. Use this hook to size a lookup table from
`component_range()`, for example. The schema can move after the callback,
so don't retain a reference to it. If a hook throws, the exception propagates
and earlier hook effects remain.

You can continue to use `ant::schema::builder` directly without extensions.

### Read-only reflection

Enable the optional reflection library before making Ant available.
It links `ant::ant` transitively and defines `ANT_REFLECTION_ENABLED=1` for
targets that link it. Core Ant alone leaves the macro undefined.

```cmake
set(ANT_BUILD_REFLECTION ON)
FetchContent_MakeAvailable(ant)
target_link_libraries(your_target PRIVATE ant::reflection)
```

Include `<ant/reflection/type.hpp>` for `type` and `type_of<T>`. You can inspect
a type without constructing an object. Register the schema extension to inspect a selected
entity's components.

```cpp
#include <print>
#include <span>

#include <ant/database.hpp>
#include <ant/reflection/registry.hpp>
#include <ant/reflection/schema_extension.hpp>
#include <ant/reflection/type.hpp>

namespace refl = ant::reflection;
struct position { float x, y; };
static_assert(refl::type_of<position>.fields()[0].name() == "x");

int main()
{
    refl::registry types;
    ant::database db{ant::schema::configure().extend<refl::schema_extension>(types).define<position>().build()};
    ant::batch changes{db.schema()};
    using spawn = ant::changeset_of<ant::create, ant::attach<position>>;
    auto selected = db.execute([](spawn cs) {
        auto e = cs.create();
        cs.attach<position>(e, 2.f, 3.f);
        return e;
    }, changes);
    db.flush(std::span{&changes, 1});

    types.visit_components(db.inspect(), selected, [](refl::const_value_ref component) {
        for (const auto& field : component.type().fields())
        {
            if (const auto* value = field.read(component).try_as<float>())
            {
                std::println("{}.{} = {}", component.type().name(), field.name(), *value);
            }
        }
    });
}
```

For a type such as `sim::position`, `name()` returns `position` and
`full_name()` returns the compiler's display spelling, `sim::position`.
Template specializations keep their arguments. Types without an identifier
such as pointers use their display spelling for both names. Relations use
the same convention. Endpoints and relation views expose `name` and
`full_name` as data members.

The extension preserves existing entries in the caller's registry. Each
definition appends its descriptor immediately, so you can inspect the registry
before `build()`. Repeated definitions across schemas produce duplicate entries.
If construction stops early, the registry retains the descriptors added so far.
Reacquire descriptor spans after adding definitions.

- `types.components()` returns one `reflection::component` per declared
  component. Use `index()` and `type()` for metadata. `read(inspect, selected)`
  returns an optional read-only reference.
- `types.relations()` returns one `reflection::relation` per declared
  relationship. Use `index()`, `name()` and `end(role)` to inspect its identity,
  role names and declared cardinalities. Pass `ant::relation_end::first` or
  `second` as the selected entity's role to `read(inspect, selected, role)`
  to get a span of entities on the opposite end.

You can also construct either descriptor directly from its internal vtable.
The descriptor borrows the vtable, which must outlive it.

`types.visit_relations(inspect, selected, visitor)` visits each populated
role on the selected entity. Internal memberships stay out of the component list.

Each field exposes its own `type()` for recursive inspection. Reading a field
from a different parent type throws `std::bad_cast`. A failed `try_as<T>()`
returns `nullptr`. When the type is known, include `<ant/reflection/for_each_field.hpp>`.
`refl::for_each_field(object, visitor)` passes the name and a typed const reference to each field.

Both paths visit named public non-static data members declared directly on
the class, in declaration order. They skip bit-fields, references and volatile
members. Pointers and unions are leaves. Values and relationship spans borrow
storage. Read them while the database is stable and reacquire them after a flush.

### Type indices

Use `ant::component_indexer::get<age>()` from `<ant/component/component_index.hpp>`
or `ant::relation_indexer::get<parenthood>()` from `<ant/relation/relation_index.hpp>`.
Each indexer accepts only types satisfying its corresponding concept and
returns an `ant::component_index` or `ant::relation_index`, respectively.
Use `ant::component_indexer::npos` and `ant::relation_indexer::npos` for invalid indices.

For an independent set of indices, include `<ant/type_indexer.hpp>` and
choose a unique tag, such as `using event_indexer = ant::basic_type_indexer<struct event_tag>;`.
Each indexer assigns indices on first use. They can vary between runs, so
avoid storing them in persistent data.

### Migrating from `ant::change_accumulator`

Replace `ant::change_accumulator changes{db.schema()};` with
`ant::batch changes{db.schema()};`. Include `<ant/batch.hpp>` to name the
type. Change helper parameters to `ant::batch&` and ordered flush inputs
to `std::span<ant::batch>`.

Pass the batch to `db.execute(system, changes)` or `binding.invoke(changes)`.
Move direct `emplace_*` calls into systems with the corresponding typed
changeset, as in the examples above. Use the batch only with the database
that owns its schema. Once flush returns, reuse it for the next round of work. See
[Batches and changesets](docs/architecture/structural-mutation.md#batches-and-changesets)
for ownership and lifetime rules.

## Design

**Signatures are the core contract.**
Systems declare exactly what they access and mutate through typed signatures: `env` for global resources, `query` for component iteration, `changeset` for structural mutations. The framework enforces these boundaries at the type level, making system dependencies explicit and machine-readable.

**A foundation for smarter scheduling.**
Explicit, typed access declarations are the groundwork for automatic task graph construction and lockless parallel dispatch. Whether that proves straightforward in practice remains to be seen, but the architecture is built with that goal in mind.

Normative architecture documentation:

- [Relationships](docs/architecture/relation.md)
- [Query lifecycle](docs/architecture/query-lifecycle.md)
- [Structural mutation](docs/architecture/structural-mutation.md)

## Testing

See [Testing ant](docs/testing.md) for test organization, commands, and conventions.
[Test scenes](docs/testing.md#scenes) generate a schema from component, entity, and relationship declarations and populate a test backend. For a schema alone, use `ant::testing::scene<"component 0 1">::make_schema()`.

## License

[MIT](LICENSE)
