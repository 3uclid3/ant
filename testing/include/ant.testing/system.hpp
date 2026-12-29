#pragma once

#include <span>
#include <type_traits>
#include <utility>

#include <ant/database.hpp>

namespace ant::testing {

struct system_fixture
{
    explicit system_fixture(ant::schema&& schema);

    template<typename T>
    auto get_env() -> T&;

    template<typename... T>
    auto set_env() -> void;

    template<typename... T>
    auto set_env(T&&... args) -> void;

    [[nodiscard]] auto contains(entity e) const noexcept -> bool;

    template<typename T>
    [[nodiscard]] auto has(entity e) const noexcept -> bool;

    template<typename T>
    [[nodiscard]] auto get(entity e) const noexcept -> const T*;

    template<typename... T>
    auto create_entity() -> entity;

    template<typename... T>
    auto create_entity(T&&... args) -> entity;

    template<typename T>
    auto execute() -> void;

    template<typename T>
    auto execute(T&& system) -> void;

    database _database;
};

inline system_fixture::system_fixture(ant::schema&& schema)
    : _database(std::move(schema))
{}

template<typename T>
auto system_fixture::get_env() -> T&
{
    return _database.execute([](env_of<T> env) -> T& {
        return env.template get<T>();
    });
}

template<typename... T>
auto system_fixture::set_env() -> void
{
    execute([](changeset_of<ant::set_env<T...>> cs) {
        (cs.template set_env<T>(), ...);
    });
}

template<typename... T>
auto system_fixture::set_env(T&&... args) -> void
{
    execute([&](changeset_of<ant::set_env<std::decay_t<T>...>> cs) {
        (cs.template set_env<std::decay_t<T>>(std::forward<T>(args)), ...);
    });
}

inline auto system_fixture::contains(entity e) const noexcept -> bool
{
    return _database.inspect().contains(e);
}

template<typename T>
auto system_fixture::has(entity e) const noexcept -> bool
{
    return _database.inspect().has<T>(e);
}

template<typename T>
auto system_fixture::get(entity e) const noexcept -> const T*
{
    return _database.inspect().get<T>(e);
}

template<typename... T>
auto system_fixture::create_entity() -> entity
{
    entity e{};
    execute([&](changeset_of<create, attach<T...>> cs) {
        e = cs.create();
        (cs.template attach<T>(e), ...);
    });
    return e;
}

template<typename... T>
auto system_fixture::create_entity(T&&... args) -> entity
{
    entity e{};
    execute([&](changeset_of<create, attach<std::decay_t<T>...>> cs) {
        e = cs.create();
        (cs.template attach<std::decay_t<T>>(e, std::forward<T>(args)), ...);
    });
    return e;
}

template<typename T>
auto system_fixture::execute() -> void
{
    execute(T());
}

template<typename T>
auto system_fixture::execute(T&& system) -> void
{
    change_accumulator accumulator{_database.schema()};
    _database.bind(std::forward<T>(system)).invoke(accumulator);
    _database.flush(std::span{&accumulator, 1});
}

} // namespace ant::testing
