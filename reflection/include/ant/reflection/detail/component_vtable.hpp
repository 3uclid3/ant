#pragma once

#include <optional>

#include <ant/component/component_index.hpp>
#include <ant/concepts.hpp>
#include <ant/entity.hpp>
#include <ant/inspector.hpp>
#include <ant/reflection/const_value_ref.hpp>
#include <ant/reflection/type.hpp>

namespace ant::reflection::detail {

struct component_vtable
{
    using read_fn = std::optional<const_value_ref> (*)(const inspector&, entity) noexcept;

    component_index index;
    const reflection::type& type;
    read_fn read;
};

template<ant::component T>
auto component_vtable_of() noexcept -> const component_vtable&;

template<ant::component T>
auto component_vtable_of() noexcept -> const component_vtable&
{
    static const component_vtable vtable{
        .index = component_indexer::get<T>(),
        .type = type_of<T>,
        .read = [](const inspector& inspect, entity e) noexcept -> std::optional<const_value_ref> {
            if (const auto* value = inspect.get<T>(e))
            {
                return const_value_ref{*value};
            }
            return std::nullopt;
        },
    };
    return vtable;
}

} // namespace ant::reflection::detail
