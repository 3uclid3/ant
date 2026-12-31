#include <ant/inspector.hpp>
#include <ant/reflection/detail/relation_vtable.hpp>
#include <ant/reflection/relation.hpp>

namespace ant::reflection {

relation::relation(const detail::relation_vtable& vtable) noexcept
    : _vtable(&vtable)
{}

auto relation::index() const noexcept -> relation_index
{
    return _vtable->index;
}

auto relation::name() const noexcept -> std::string_view
{
    return _vtable->name;
}

auto relation::full_name() const noexcept -> std::string_view
{
    return _vtable->full_name;
}

auto relation::end(relation_end role) const noexcept -> const endpoint&
{
    return _vtable->end(role).descriptor;
}

auto relation::read(const inspector& inspect, entity e, relation_end role) const noexcept -> std::span<const entity>
{
    if (!inspect.contains(e))
    {
        return {};
    }
    return _vtable->end(role).read(inspect, e);
}

} // namespace ant::reflection
