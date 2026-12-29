#pragma once

#include <array>
#include <cstddef>
#include <utility>

#include <ant.testing/component.hpp>
#include <ant.testing/detail/scene/plan.hpp>
#include <ant.testing/detail/scene/relation.hpp>
#include <ant.testing/scene_error.hpp>
#include <ant.testing/scene_text.hpp>
#include <ant/schema.hpp>

namespace ant::testing {

template<scene_text Text>
struct scene
{
private:
    using plan = detail::scene::plan<Text>;

    consteval
    {
        detail::scene::validate_relations<Text>();
    }

public:
    using entities = typename plan::handles;

    template<scene_text Name>
    using relation = detail::scene::generated_relation<Text, detail::scene::require_relation<Text, Name>()>;

    template<scene_text Name>
    using role = detail::scene::role<detail::scene::require_role<Text, Name>()>;

    static auto make_schema() -> schema;

    template<typename Backend>
    static auto setup(Backend&& backend) -> entities;
};

template<scene_text Text>
auto scene<Text>::make_schema() -> schema
{
    schema::builder builder;

    template for (constexpr auto decl : plan::data.relations)
    {
        builder.define<detail::scene::generated_relation<Text, decl>>();
    }

    template for (constexpr auto index : plan::data.indices)
    {
        builder.define<component<index>>();
    }
    return builder.build();
}

template<scene_text Text>
template<typename Backend>
auto scene<Text>::setup(Backend&& backend) -> entities
{
    std::array<entity, plan::data.count> handles{};
    backend.begin(handles.size());

    template for (constexpr auto item : plan::data.components)
    {
        backend.template attach<component<item.index>>(item.owner, item.value);
    }

    template for (constexpr auto edge : plan::data.links)
    {
        using Relation = relation<detail::scene::spelling<Text, edge.name>()>;
        backend.template link<Relation>(edge.first, edge.second);
    }

    backend.build(handles);
    return [&]<std::size_t... I>(std::index_sequence<I...>) {
        return entities{handles[I]...};
    }(std::make_index_sequence<plan::data.count>{});
}

} // namespace ant::testing
