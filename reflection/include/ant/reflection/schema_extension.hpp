#pragma once

#include <ant/concepts.hpp>
#include <ant/reflection/detail/component_vtable.hpp>
#include <ant/reflection/detail/relation_vtable.hpp>
#include <ant/reflection/registry.hpp>

namespace ant::reflection {

class schema_extension
{
public:
    explicit schema_extension(registry& output) noexcept;

    template<typename T>
    auto define() -> void;

private:
    registry& _registry;
};

template<typename T>
auto schema_extension::define() -> void
{
    if constexpr (ant::relation<T>)
    {
        _registry._relations.push_back(relation{detail::relation_vtable_of<T>()});
    }
    else
    {
        _registry._components.push_back(component{detail::component_vtable_of<T>()});
    }
}

} // namespace ant::reflection
