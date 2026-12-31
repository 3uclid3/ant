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

## Guides

- [Link entities and query relationships by role](docs/guides/relationships.md)
- [Extend a schema](docs/guides/schema.md) and [look up type indices](docs/guides/schema.md#type-indices)
- [Inspect fields and relationships with read-only reflection](docs/guides/reflection.md)
- [Set up the scheduler and declare system dependencies](docs/guides/scheduler.md)
- [Migrate from `ant::change_accumulator` to `ant::batch`](docs/guides/migration.md)

## Design

Systems declare their dependencies through typed parameters. An `env`
provides global resources, a `query` selects components, and a `changeset`
records structural mutations. These declarations let Ant enforce access
at compile time and lay the groundwork for automatic parallel scheduling.

The architecture documents define the rules for [relationships](docs/architecture/relation.md),
[query lifecycle](docs/architecture/query-lifecycle.md), and
[structural mutation](docs/architecture/structural-mutation.md).

## Testing

See [Testing ant](docs/testing.md) for commands, conventions, and [test scenes](docs/testing.md#scenes).

## License

[MIT](LICENSE)
