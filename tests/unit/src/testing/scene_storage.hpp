#pragma once

#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/schema.hpp>

#include "scene_backend.hpp"

namespace ant::detail {

template<typename Scene>
struct scene_storage
{
    // The catalog keeps a pointer to the owned schema.
    scene_storage() = default;
    scene_storage(const scene_storage&) = delete;
    scene_storage(scene_storage&&) = delete;
    auto operator=(const scene_storage&) -> scene_storage& = delete;
    auto operator=(scene_storage&&) -> scene_storage& = delete;

    schema types{Scene::make_schema()};
    entity_registry registry;
    catalog tables{types};
    typename Scene::entities entities{Scene::setup(scene_backend{types, registry, tables})};
};

} // namespace ant::detail
