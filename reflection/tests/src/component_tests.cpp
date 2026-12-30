#include <ant/reflection/component.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/inspector.hpp>
#include <ant/reflection/detail/component_vtable.hpp>

#include "testing/scene_store.hpp"

namespace ant::reflection { namespace {

using velocity = testing::component<1>;
using scene = testing::scene<"entity moving 1=7\nentity stationary 0">;

struct fixture : ant::detail::scene_store<scene>
{
    inspector inspect{storage};
    component speed{detail::component_vtable_of<velocity>()};
};

TEST_CASE_FIXTURE(fixture, "reflection::component::read: returns a value only when the entity has the component")
{
    const auto value = speed.read(inspect, entities.moving);
    REQUIRE(value.has_value());
    CHECK_EQ(value->try_as<velocity>(), inspect.get<velocity>(entities.moving));
    CHECK_FALSE(speed.read(inspect, entities.stationary).has_value());
}

TEST_CASE_FIXTURE(fixture, "reflection::component::read: returns no value for an invalid handle")
{
    CHECK_FALSE(speed.read(inspect, entity{999}).has_value());
}

}} // namespace ant::reflection
