#pragma once

#include <initializer_list>
#include <span>

#include <ant/detail/core/containers.hpp>
#include <ant/entity.hpp>
#include <ant/reflection/component.hpp>
#include <ant/reflection/const_value_ref.hpp>
#include <ant/reflection/relation.hpp>
#include <ant/reflection/relation_view.hpp>

namespace ant::reflection {

class registry
{
public:
    [[nodiscard]] auto components() const noexcept -> std::span<const component>;
    [[nodiscard]] auto relations() const noexcept -> std::span<const relation>;

    template<typename Visitor>
    auto visit_components(const inspector& inspect, entity e, Visitor&& visitor) const -> void;

    template<typename Visitor>
    auto visit_relations(const inspector& inspect, entity e, Visitor&& visitor) const -> void;

private:
    ant::detail::vector<component> _components;
    ant::detail::vector<relation> _relations;

    friend class schema_extension;
};

template<typename Visitor>
auto registry::visit_components(const inspector& inspect, entity e, Visitor&& visitor) const -> void
{
    for (const auto& entry : _components)
    {
        if (auto value = entry.read(inspect, e))
        {
            visitor(const_value_ref{*value});
        }
    }
}

template<typename Visitor>
auto registry::visit_relations(const inspector& inspect, entity e, Visitor&& visitor) const -> void
{
    for (const auto& entry : _relations)
    {
        for (const auto role : {relation_end::first, relation_end::second})
        {
            const auto related = entry.read(inspect, e, role);
            if (!related.empty())
            {
                visitor(relation_view{entry.index(), entry.name(), entry.full_name(), role, related});
            }
        }
    }
}

} // namespace ant::reflection
