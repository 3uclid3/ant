# AGENTS.md

## Project overview

`ant` is an experimental, database-oriented Entity Component System library for C++26. Its public API is under `include/ant`, implementation files are under `src`, and tests are under `tests`.

## Build and test

The project requires CMake 3.30+, Ninja, and a C++26 compiler with reflection support (currently GCC 16+ with `-freflection`).

```sh
cmake --preset debug
cmake --build build
ctest --test-dir build --output-on-failure
```

Use the `release` preset for release builds and `coverage` for coverage builds. Run a focused test or test suite with:

```sh
ctest --test-dir build -R <name> --output-on-failure
ctest --test-dir build -L unit --output-on-failure
ctest --test-dir build -L compile --output-on-failure
```

## Code conventions

- Follow the repository `.clang-format`; format changed C++ files with `clang-format -i`.
- Keep function declarations and definitions separate, even in headers. Explicitly defaulted functions may remain in the enclosing class or struct, and valid correctness-driven exceptions are allowed.
- Keep out-of-class definitions in declaration order: define nested class and struct methods first, each in their declaration order, then define the enclosing type's methods in declaration order.
- Order includes in library files as follows, with one blank line between groups: standard-library headers, external-library headers, `ant`/`ant.testing` headers, then local quoted headers.
- Keep public headers in `include/ant` and implementation details in `include/ant/detail` or `src/detail`.
- Add new library source and public header files to `target_sources` in `CMakeLists.txt`.
- Preserve the typed-signature design around `env`, `query`, and `changeset`.
- Give each class only the dependencies it needs. When a constructor already requires an internal type, keep it directly usable unless restricting access protects an additional invariant.
- Treat warnings as errors and avoid introducing compiler warnings.

## Tests

- Before adding or changing tests, read [docs/testing.md](docs/testing.md) for testing philosophy and conventions.
- Use the fewest dependencies possible in each unit test. Construct the unit directly with its immediate dependencies. For example, test `ant::env` with `ant::detail::env_registry` without creating an `ant::database`.
- Build and run the full test suite before finishing a code change.

## Documentation

- Keep documentation centralized under `docs/`.
- `docs/architecture/` is normative: implemented architecture or approved target architecture.
- `docs/draft/` contains unapproved proposals, not requirements.
- Confirm architectural semantics with the user; implementation alone does not establish intended architecture.

Keep changes focused, and update `README.md` when public usage or requirements change.
