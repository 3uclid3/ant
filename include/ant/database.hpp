#pragma once

#include <span>
#include <utility>

#include <ant/batch.hpp>
#include <ant/binding.hpp>
#include <ant/changeset.hpp>
#include <ant/detail/changeset/lifecycle_registry.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/store/store.hpp>
#include <ant/detail/system/system_arguments.hpp>
#include <ant/detail/type_traits/system_traits.hpp>
#include <ant/env.hpp>
#include <ant/inspector.hpp>
#include <ant/query.hpp>
#include <ant/schema.hpp>

namespace ant {

class database
{
public:
    explicit database(ant::schema schema);

    database(const database&) = delete;
    auto operator=(const database&) -> database& = delete;

    database(database&&) = delete;
    auto operator=(database&&) -> database& = delete;

    auto schema() const noexcept -> const ant::schema&;
    auto inspect() const noexcept -> inspector;

    template<detail::component_type Component, typename T>
    auto on_attach(T&& func) -> void;

    template<detail::component_type Component, typename T>
    auto on_detach(T&& func) -> void;

    template<typename T>
    auto bind(T&& func) -> binding;

    template<typename T>
    requires(!detail::system_traits<T>::has_changeset)
    auto execute(T&& func) -> detail::system_traits<T>::returns;

    template<typename T>
    requires(detail::system_traits<T>::has_changeset)
    auto execute(T&& func, batch& changes) -> detail::system_traits<T>::returns;

    auto flush(std::span<batch> batches) -> void;

private:
    detail::store _store;
    detail::lifecycle_registry _lifecycle{_store.schema.component_range()};
};

inline auto database::schema() const noexcept -> const ant::schema&
{
    return _store.schema;
}

inline auto database::inspect() const noexcept -> inspector
{
    return inspector(_store);
}

template<detail::component_type Component, typename T>
auto database::on_attach(T&& func) -> void
{
    ANT_ASSERT(_store.schema.is_defined<Component>(), "component is not defined in schema");
    _lifecycle.on_attach<Component>(basic_binding<entity, Component&>(_store, std::forward<T>(func)));
}

template<detail::component_type Component, typename T>
auto database::on_detach(T&& func) -> void
{
    ANT_ASSERT(_store.schema.is_defined<Component>(), "component is not defined in schema");
    _lifecycle.on_detach<Component>(basic_binding<entity, const Component&>(_store, std::forward<T>(func)));
}

template<typename T>
auto database::bind(T&& func) -> binding
{
    return binding(_store, std::forward<T>(func));
}

template<typename T>
requires(!detail::system_traits<T>::has_changeset)
auto database::execute(T&& func) -> detail::system_traits<T>::returns
{
    detail::system_arguments_for<T> arguments;
    return arguments.invoke(_store, std::forward<T>(func));
}

template<typename T>
requires(detail::system_traits<T>::has_changeset)
auto database::execute(T&& func, batch& changes) -> detail::system_traits<T>::returns
{
    ANT_ASSERT(&changes.schema() == &schema(), "batch belongs to another database");
    detail::system_arguments_for<T> arguments;
    return arguments.invoke(_store, changes._accumulator, std::forward<T>(func));
}

} // namespace ant
