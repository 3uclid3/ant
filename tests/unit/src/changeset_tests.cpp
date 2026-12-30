#include <ant/changeset.hpp>
#include <doctest/doctest.h>

#include <type_traits>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator_consumer.hpp>
#include <ant/detail/system/system_arguments.hpp>

#include "testing/scene_store.hpp"

namespace ant { namespace {

static_assert(!std::is_constructible_v<changeset_of<create>, detail::change_accumulator&, detail::entity_registry&>);

template<testing::scene_text Text>
struct fixture : detail::scene_store<testing::scene<Text>>
{
    template<typename F>
    auto invoke(F func) -> void;

    detail::change_accumulator _accumulator{this->storage.schema};
};

template<testing::scene_text Text>
template<typename F>
auto fixture<Text>::invoke(F func) -> void
{
    detail::system_arguments<typename detail::function_traits<F>::argument_types> arguments;
    arguments.invoke(this->storage, func, _accumulator);
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::create: creates an entity")
{
    invoke([&](changeset_of<create> cs) {
        const entity e = cs.create();
        CHECK(storage.entities.contains(e));
    });
}

TEST_CASE_FIXTURE(fixture<"entity target">, "changeset::destroy: emplace destroy change")
{
    invoke([&](changeset_of<destroy> cs) { cs.destroy(entities.target); });

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::destroy_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0\nentity target">, "changeset::attach: emplace attach change")
{
    invoke([&](changeset_of<attach<testing::component<0>>> cs) { cs.attach<testing::component<0>>(entities.target); });

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::attach_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"entity target 0">, "changeset::detach: emplace detach change")
{
    invoke([&](changeset_of<detach<testing::component<0>>> cs) { cs.detach<testing::component<0>>(entities.target); });

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::detach_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::set_env: emplace set change")
{
    invoke([&](changeset_of<set_env<testing::component<0>>> cs) { cs.set_env<testing::component<0>>(); });

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::set_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::unset: emplace unset change")
{
    invoke([&](changeset_of<unset_env<testing::component<0>>> cs) { cs.unset_env<testing::component<0>>(); });

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::unset_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

}} // namespace ant
