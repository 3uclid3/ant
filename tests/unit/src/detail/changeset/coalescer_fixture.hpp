#pragma once

#include <ant/change_accumulator.hpp>
#include <ant/detail/changeset/change_coalescer.hpp>

#include "testing/scene_storage.hpp"

namespace ant::detail {

template<typename Scene>
struct coalescer_fixture : scene_storage<Scene>
{
    auto coalesce() -> coalesced_changes;

    change_accumulator accumulator{this->types};
    change_coalescer coalescer{this->types, this->registry, this->tables};
};

template<typename Scene>
auto coalescer_fixture<Scene>::coalesce() -> coalesced_changes
{
    coalescer.consume(accumulator);
    return coalescer.coalesce();
}

} // namespace ant::detail
