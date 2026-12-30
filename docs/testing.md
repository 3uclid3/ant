# Testing ant

## Test organization

Core tests live under [tests/](../tests/), covering the library in `include/ant`
and `src/`. Extensions keep their tests alongside their implementation
under `<extension>/tests/`.

| Suite | Location | Purpose |
| --- | --- | --- |
| Core unit tests | [tests/unit/src](../tests/unit/src/) | Runtime unit tests using doctest. |
| Core compile-time API tests | [tests/compile/src](../tests/compile/src/) | Checks that supported API usage compiles and unsupported usage fails to compile. |
| Core integration tests | [tests/integration/src](../tests/integration/src/) | Tests of sequences of interactions across core subsystems, using doctest assertions. |
| Testing library unit tests | [testing/tests/unit/src](../testing/tests/unit/src/) | Scene text, parsing, relation validation, schema generation, backend interface and system fixture tests using doctest. |
| Scheduler unit tests | [scheduler/tests/src](../scheduler/tests/src/) | Runtime unit tests using doctest. |
| Standalone headers | [CMake helper](../cmake/AntTests.cmake) | Compiles each supported header in its own translation unit. |

Tests for `ant.testing` use public Ant headers. The scene description validates
relations at compile time. Unit tests call the same `constexpr` parser and
`validate_relations` functions at runtime to check for `scene_error`.
Keep storage-specific
checks in the [core backend tests](../tests/unit/src/detail/store/scene_backend_tests.cpp).
This lets the testing library suite run without access to Ant's internal
registry or tables.

Each runtime suite owns its `src/main.cpp`. The entry point defines
`DOCTEST_CONFIG_IMPLEMENT` and calls
[`ant::testing::install_default_assert_handler()`](../testing/include/ant.testing/doctest.hpp)
before running doctest. This reports failed Ant assertions as fatal test
failures with the original condition, optional message and source location.
Only suites using this header need doctest.

## Running tests

```sh
cmake --preset debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Use the `release` preset for release builds and `coverage` for coverage builds.
For focused runs, select tests by name or suite label:

```sh
ctest --test-dir build -R <name> --output-on-failure
ctest --test-dir build -L unit --output-on-failure
ctest --test-dir build -L integration --output-on-failure
ctest --test-dir build -L aggregate --output-on-failure
ctest --test-dir build -L compile --output-on-failure
```

CTest runs each doctest case separately and also runs each runtime suite in
one process as `<target>_all` to expose shared state between cases. The
`aggregate` label selects these full runs across unit and integration suites.

The `unit` label includes enabled extensions. To run only
the testing library suite or its parser cases, use

```sh
ctest --test-dir build/testing/tests --output-on-failure
ctest --test-dir build/testing/tests -R '^scene parser:' --output-on-failure
```

Run the full test suite before finishing a code change.

[Shared CMake helpers](../cmake/AntTests.cmake) register doctest suites
with `ant_add_unit_tests` or `ant_add_integration_tests` and compile-time cases with `ant_compile_test`
or `ant_compile_fail_test`. Register core compile cases in
[tests/compile/CMakeLists.txt](../tests/compile/CMakeLists.txt).
CTest builds these targets on demand, so a normal
build alone does not verify the compile-time suite.

Start each expected-failure `.cpp` file with a single-line comment like this
one from `type_list_index_of_not_found.cpp`.

```cpp
// expected-error: type_list_index_of: type not found in type_list
```

Register the test with `ant_compile_fail_test(type_list_index_of_not_found "")`.
CTest reads the first line at test time and matches the CMake regular expression
against GCC's first error message. Prefer a stable fragment of an Ant assertion
or the rejected operation. Avoid paths, line numbers and exact type formatting.

Keep one invalid operation per file. The test fails if the build succeeds,
if no error is found, or if the first error does not match. A mismatch prints
the build output. To see the matched diagnostic for a passing case, run
`ctest --test-dir build -V -R '^type_list_index_of_not_found$'`.

### Standalone headers

Add a header to its library's public `FILE_SET HEADERS` and reconfigure.
`ant_add_header_tests` automatically covers every listed header outside
`detail/`, including forward and signature headers. Each generated source
includes just that header and uses the owning target's consumer requirements.
Only `ant.testing/doctest.hpp` also needs `doctest::doctest`. These checks
use the checkout's include directories, so they cannot detect files omitted
from the distribution.

Use the `header` label for these checks alone or `compile` for all compile tests.
Each test name contains the include path.

```sh
cmake --preset debug
ctest --test-dir build -L header --output-on-failure
ctest --test-dir build -R '^header/ant/database\.hpp$' --output-on-failure

cmake --preset release -B build/release
ctest --test-dir build/release -L compile --output-on-failure

cmake --preset debug -B build/no-scheduler -DANT_BUILD_SCHEDULER=OFF -DANT_BUILD_TESTING=OFF
ctest --test-dir build/no-scheduler -L header --output-on-failure
```

With `ANT_BUILD_TESTS=ON`, the test suites require `ant::testing` even when
`ANT_BUILD_TESTING=OFF`, so the last configuration still checks its headers.
Disabling `ANT_BUILD_TESTS` skips all probes and the doctest fetch.

## Writing tests

### One behavior per unit test

A unit test should validate one observable behavior or invariant. If a failure
could represent several independent behaviors, those should generally be separate
tests.

One behavior does not necessarily mean one assertion. Several assertions can
establish different parts of the same expected outcome. The distinction is
whether they describe one behavior or combine independent responsibilities.

For example, checking that an empty query's `begin()` equals its `end()` tests one
behavior. Combining that with checks for entity lookup and optional-component
access would combine independent behaviors and should be split into separate
tests.

### Regression tests

When fixing a bug in existing code, first add a test in the appropriate suite
that reproduces the bug, and run it to confirm that it fails for the expected
reason. Then fix the bug and rerun the test to confirm that it passes. Keep the
test as a regression test.

### Integration tests

Use integration tests when the behavior under test is the interaction between
subsystems, rather than when several subsystems are merely involved in setup.
For example, exercise a sequence of systems using queries, changesets, and
environment values, with flushes between steps, to verify how those operations
work together. Include parallel execution where it is relevant to the behavior
being tested.

### File conventions

Register new test files in the relevant test suite's `CMakeLists.txt`.

In unit test files, include the tested header first, immediately followed by
doctest. Follow these with the repository's usual blank-line-separated include
groups: standard-library headers, external-library headers, `ant` and
`ant.testing` headers, then local quoted headers. Format changed C++ files with
`clang-format -i` using the repository's [.clang-format](../.clang-format).
Warnings are treated as errors; test changes must not introduce compiler warnings.

## Test helpers

The `ant::testing` library provides reusable components, scenes, and a
system fixture through the `<ant.testing/...>` headers. Its source lives under
[testing/](../testing/).

### Indexed components

[`testing::component<Index>`](../testing/include/ant.testing/component.hpp)
provides distinct component types without having to declare a separate struct
for each one. Each has a static `index` and a mutable `std::size_t value` that
defaults to that index. For example, `component<0>` and `component<1>` are
different types, and `component<1>{42}` has a value of `42`.

### Scenes

[`testing::scene<Text>`](../testing/include/ant.testing/scene.hpp)
describes initial test data at compile time. The description owns no storage.
A fixture chooses a backend and owns the resources used by the test.

When a test needs only a schema, declare the component indices and call
`make_schema()` without creating any entities.

```cpp
auto schema = ant::testing::scene<"component 0 1">::make_schema();
```

For a scene with entities and relationships, the schema also includes the
types used by those declarations.

```cpp
using family = testing::scene<R"(
    component 2 7
    relation parenthood one:parent many:child

    entity owner 0=42 1
    entity existing 0
    entity added

    link parenthood owner existing
)">;

using parenthood = family::relation<"parenthood">;
using parent = family::role<"parent">;
using child = family::role<"child">;

auto types = family::make_schema();
```

`make_schema()` registers every component used by an entity and every
declared relation with its two membership types. In this example, the
action can also attach components 2 and 7 even though no entity starts
with either one.

- Write one declaration per line. Blank lines and indentation are optional.
- `component index [index ...]` registers one or more unsigned decimal
  indices without attaching anything. Repeated registrations and indices
  already used on entities are counted once. Only entities take values.
- `relation name one:role many:other` declares two distinct roles. Each
  endpoint accepts `one` or `many`. Relation and role names use ASCII letters,
  digits and underscores and cannot start with a digit.
- `entity name [index[=value] ...]` declares a live entity. Each name must
  be a unique C++ member identifier. Indices and values are unsigned decimal
  integers. A bare index uses that index as the component value.
- `link relation first second` connects two distinct, previously declared
  entities in role order. The scene must declare the relation. Both
  memberships are implicit.

`Scene::relation<Name>` and `Scene::role<Name>` expose types generated from
text declarations. A relation's name, ordered roles and cardinalities
determine its C++ type. To share declarations across tests, concatenate
`scene_text` values with a newline between declarations.

`scene_text<N>` stores exactly `N` characters, excluding the literal’s trailing
`\0`. It converts to `std::string_view` and preserves embedded null characters.

```cpp
constexpr testing::scene_text header{"relation assignment one:driver one:vehicle\\n"};
using assignment = testing::scene<header>::relation<"assignment">;
using pair = testing::scene<header + testing::scene_text{"entity a\\nentity b"}>;
```

#### Backend interface

`Scene::setup(backend)` returns `Scene::entities`, an aggregate of named
`ant::entity` handles in declaration order. For example, the result of
`family::setup(backend)` has members `owner`, `existing` and `added`. A
backend may be temporary. The underlying storage must outlive use of the
handles.

Setup calls the following operations in order. Entity arguments before
`build` are zero-based declaration indices.

1. `begin(count)` starts a new scene.
2. `attach<testing::component<I>>(owner, value)` receives each component.
3. `link<Relation>(first, second)` receives each link.
4. `build(std::span<entity> handles)` writes actual handles in declaration order.

#### Database setup

Use [`testing::database_scene_backend`](../testing/include/ant.testing/database_scene_backend.hpp)
to load a scene through the public database API. The backend records entity
creation, component attachments and links in its own accumulator and flushes
once before returning the named handles.

```cpp
database db{family::make_schema()};
const auto entities = family::setup(testing::database_scene_backend{db});
```

Declare initial links in the scene. Keep the operations under test and their
flushes visible in the test body.

#### Core test fixtures

The [storage backend](../tests/unit/src/testing/scene_backend.hpp)
belongs to core unit tests. It validates the schema and link cardinalities
before allocating entities. Missing schema types, duplicate links and
cardinality conflicts throw `ant::testing::scene_error`, derived from
`std::runtime_error`. Invalid scene syntax still fails at compile time.
After validation, the backend inserts rows directly into their final tables. Entities without components or links have no table row.

Core tests use [`scene_store<Scene>`](../tests/unit/src/testing/scene_store.hpp)
to own a complete store and the named entity handles. Use
`auto [storage, entities] = scene_store<family>{};` to access them separately.

The [coalescer fixture](../tests/unit/src/detail/changeset/coalescer_fixture.hpp)
extends `scene_store<Scene>` with an accumulator and coalescer. Using the
`family` description above, a core test can start with an existing link
without invoking the coalescer during setup.

```cpp
coalescer_fixture<family> ctx;
ctx.accumulator.emplace_link<parenthood, parent, child>(
    ctx.entities.owner, ctx.entities.added);
const auto changes = ctx.coalesce();
```

`ctx.coalesce()` consumes the fixture accumulator and returns the coalesced
changes. Use `ctx.coalescer.consume(...)` directly for intermediate batches
or to control the order of multiple accumulators.

### System fixture

[`testing::system_fixture`](../testing/include/ant.testing/system.hpp) owns a
database initialized from a supplied schema. It provides helpers to create
entities, set and retrieve environment values, inspect entity components, and
execute a system. Entity creation, environment setup, and system execution flush
their accumulated changes before returning.

`get_env<T>()` returns a mutable reference to an existing environment value.
`get<T>(e)` returns a pointer to the entity's component or `nullptr` if absent.
Keep the fixture alive while using these results and look them up again after
a flush.

## Coverage

Coverage is monitored during early development, with exceptions allowed to keep
iteration practical. Test meaningful behavior rather than adding tests solely
to raise the coverage percentage. Stricter enforcement is planned for the 0.1.0
release.

See the [coverage workflow](../.github/workflows/coverage.yml) for how reports are
generated and [codecov.yml](../codecov.yml) for configured targets and tolerances.
