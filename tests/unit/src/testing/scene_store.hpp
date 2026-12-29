#pragma once

#include <ant/detail/store/store.hpp>

#include "scene_backend.hpp"

namespace ant::detail {

template<typename Scene>
struct scene_store
{
    store storage{Scene::make_schema()};
    typename Scene::entities entities{Scene::setup(scene_backend{storage.schema, storage.entities, storage.catalog})};
};

} // namespace ant::detail
