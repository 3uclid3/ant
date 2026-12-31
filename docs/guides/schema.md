# Schema extensions

Use `ant::schema::configure().extend<Extension>(args...)` to construct an
extension before defining any types. Each extension provides a
`define<T>()` hook. For example, this extension writes component indices
to a vector owned by the application. Both examples use the `position` and
`velocity` types from the [quick example](../../README.md#quick-example).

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

## Extension lifecycle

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

## Type indices

For the types in the [relationships example](relationships.md), use
`ant::component_indexer::get<age>()` from `<ant/component/component_index.hpp>`
or `ant::relation_indexer::get<parenthood>()` from `<ant/relation/relation_index.hpp>`.
Each indexer accepts only types satisfying its corresponding concept and
returns an `ant::component_index` or `ant::relation_index`, respectively.
Use `ant::component_indexer::npos` and `ant::relation_indexer::npos` for invalid indices.

For an independent set of indices, include `<ant/type_indexer.hpp>` and
choose a unique tag, such as `using event_indexer = ant::basic_type_indexer<struct event_tag>;`.
Each indexer assigns indices on first use. They can vary between runs, so
avoid storing them in persistent data.
