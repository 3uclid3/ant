#pragma once

#include <ant/change_accumulator.hpp>
#include <ant/detail/changeset/change_coalescer.hpp>

#include "testing/scene_store.hpp"

namespace ant::detail {

template<typename Scene>
struct coalescer_fixture : scene_store<Scene>
{
    auto coalesce() -> coalesced_changes;

    change_accumulator accumulator{this->storage.schema};
    change_coalescer coalescer{this->storage.schema, this->storage.entities, this->storage.catalog};
};

template<typename Scene>
auto coalescer_fixture<Scene>::coalesce() -> coalesced_changes
{
    coalescer.consume(accumulator);
    return coalescer.coalesce();
}

} // namespace ant::detail
