# Read-only reflection

To enable reflection, replace the final two calls in the
[FetchContent setup](../../README.md#fetchcontent) with the lines below.
The optional reflection library links `ant::ant` transitively and defines
`ANT_REFLECTION_ENABLED=1` for targets that link it. Core Ant alone leaves
the macro undefined.

```cmake
set(ANT_BUILD_REFLECTION ON)
FetchContent_MakeAvailable(ant)
target_link_libraries(your_target PRIVATE ant::reflection)
```

## Inspect an entity

Include `<ant/reflection/type.hpp>` for `type` and `type_of<T>`. You can inspect
a type without constructing an object. Register the [schema extension](schema.md)
to inspect a selected entity's components.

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

## Type names

For a type such as `sim::position`, `name()` returns `position` and
`full_name()` returns the compiler's display spelling, `sim::position`.
Template specializations keep their arguments. Types without an identifier
such as pointers use their display spelling for both names. Relations use
the same convention. Endpoints and relation views expose `name` and
`full_name` as data members.

## Registry and descriptors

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

## Reading fields

Each field exposes its own `type()` for recursive inspection. Reading a field
from a different parent type throws `std::bad_cast`. A failed `try_as<T>()`
returns `nullptr`. When the type is known, include `<ant/reflection/for_each_field.hpp>`.
`refl::for_each_field(object, visitor)` passes the name and a typed const reference to each field.

Both paths visit named public non-static data members declared directly on
the class, in declaration order. They skip bit-fields, references and volatile
members. Pointers and unions are leaves. Values and relationship spans borrow
storage. Read them while the database is stable and reacquire them after a flush.
