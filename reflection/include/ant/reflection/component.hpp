#pragma once

#include <optional>

#include <ant/component/component_index.hpp>
#include <ant/entity.hpp>
#include <ant/reflection/const_value_ref.hpp>
#include <ant/reflection/type.hpp>

namespace ant { class inspector; }

namespace ant::reflection {

namespace detail { struct component_vtable; }

class component
{
public:
    [[nodiscard]] auto index() const noexcept -> component_index;
    [[nodiscard]] auto type() const noexcept -> const reflection::type&;
    [[nodiscard]] auto read(const inspector& inspect, entity e) const noexcept -> std::optional<const_value_ref>;

private:
    explicit component(const detail::component_vtable& vtable) noexcept;

    const detail::component_vtable* _vtable;

    friend class schema_extension;
};

} // namespace ant::reflection
