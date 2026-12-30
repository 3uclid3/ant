#include <ant/reflection/registry.hpp>

namespace ant::reflection {

auto registry::components() const noexcept -> std::span<const component>
{
    return _components;
}

auto registry::relations() const noexcept -> std::span<const relation>
{
    return _relations;
}

} // namespace ant::reflection
