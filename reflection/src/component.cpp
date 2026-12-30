#include <ant/inspector.hpp>
#include <ant/reflection/component.hpp>
#include <ant/reflection/detail/component_vtable.hpp>

namespace ant::reflection {

component::component(const detail::component_vtable& vtable) noexcept
    : _vtable(&vtable)
{}

auto component::index() const noexcept -> component_index
{
    return _vtable->index;
}

auto component::type() const noexcept -> const reflection::type&
{
    return _vtable->type;
}

auto component::read(const inspector& inspect, entity e) const noexcept -> std::optional<const_value_ref>
{
    if (!inspect.contains(e))
    {
        return std::nullopt;
    }
    return _vtable->read(inspect, e);
}

} // namespace ant::reflection
