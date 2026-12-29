#pragma once

#include <cstddef>
#include <meta>
#include <span>
#include <string_view>
#include <vector>

#include <ant.testing/detail/scene/description.hpp>
#include <ant.testing/detail/scene/parser.hpp>
#include <ant.testing/scene_error.hpp>
#include <ant.testing/scene_text.hpp>
#include <ant/entity.hpp>

namespace ant::testing::detail::scene {

template<scene_text Text>
struct plan
{
    struct handles;

    struct instructions
    {
        std::size_t count;
        std::span<const std::size_t> indices;
        std::span<const declaration> relations;
        std::span<const attachment> components;
        std::span<const link> links;
    };

    consteval
    {
        std::vector<std::meta::info> fields;
        for (auto name : parser::parse(Text).names)
        {
            fields.push_back(std::meta::data_member_spec(^^entity, {.name = name}));
        }
        std::meta::define_aggregate(^^handles, fields);
    }

    static constexpr auto data = [] consteval {
        const auto scene = parser::parse(Text);
        return instructions{scene.names.size(), std::define_static_array(scene.indices), std::define_static_array(scene.relations), std::define_static_array(scene.components), std::define_static_array(scene.links)};
    }();
};

template<scene_text Text>
constexpr auto find_relation(std::string_view name) -> const declaration*;

template<scene_text Text>
constexpr auto validate_relations() -> void;

template<scene_text Text, scene_text Name>
consteval auto require_relation() -> declaration;

template<scene_text Text, scene_text Name>
consteval auto require_role();

template<scene_text Text>
constexpr auto find_relation(std::string_view name) -> const declaration*
{
    for (const auto& decl : plan<Text>::data.relations)
    {
        if (decl.name.view(Text) == name)
        {
            return &decl;
        }
    }
    return nullptr;
}

template<scene_text Text>
constexpr auto validate_relations() -> void
{
    for (const auto& edge : plan<Text>::data.links)
    {
        const auto name = edge.name.view(Text);
        if (!find_relation<Text>(name))
        {
            throw scene_error("unknown scene relation");
        }
    }
}

template<scene_text Text, scene_text Name>
consteval auto require_relation() -> declaration
{
    constexpr auto decl = find_relation<Text>(Name);
    static_assert(decl != nullptr, "unknown scene relation");
    return *decl;
}

template<scene_text Text, scene_text Name>
consteval auto require_role()
{
    for (const auto& decl : plan<Text>::data.relations)
    {
        if (decl.first.role.view(Text) == Name || decl.second.role.view(Text) == Name)
        {
            return Name;
        }
    }
    throw scene_error("unknown scene role");
}

} // namespace ant::testing::detail::scene
