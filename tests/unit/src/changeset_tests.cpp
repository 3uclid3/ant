#include <ant/changeset.hpp>
#include <doctest/doctest.h>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator_consumer.hpp>

#include "testing/scene_store.hpp"

namespace ant { namespace {

template<testing::scene_text Text>
struct fixture : detail::scene_store<testing::scene<Text>>
{
    template<typename... C>
    auto make_changeset() -> changeset_of<C...>;

    change_accumulator _accumulator{this->storage.schema};
};

template<testing::scene_text Text>
template<typename... C>
auto fixture<Text>::make_changeset() -> changeset_of<C...>
{
    return changeset_of<C...>{_accumulator, this->storage.entities};
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::create: creates an entity")
{
    changeset_of cs = make_changeset<create>();

    const entity e = cs.create();

    CHECK(storage.entities.contains(e));
}

TEST_CASE_FIXTURE(fixture<"entity target">, "changeset::destroy: emplace destroy change")
{
    changeset_of cs = make_changeset<destroy>();
    cs.destroy(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::destroy_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0\nentity target">, "changeset::attach: emplace attach change")
{
    changeset_of cs = make_changeset<attach<testing::component<0>>>();
    cs.attach<testing::component<0>>(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::attach_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"entity target 0">, "changeset::detach: emplace detach change")
{
    changeset_of cs = make_changeset<detach<testing::component<0>>>();
    cs.detach<testing::component<0>>(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::detach_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::set_env: emplace set change")
{
    changeset_of cs = make_changeset<set_env<testing::component<0>>>();
    cs.set_env<testing::component<0>>();

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::set_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

TEST_CASE_FIXTURE(fixture<"component 0">, "changeset::unset: emplace unset change")
{
    changeset_of cs = make_changeset<unset_env<testing::component<0>>>();
    cs.unset_env<testing::component<0>>();

    REQUIRE_EQ(_accumulator.size(), 1u);
    CHECK(std::holds_alternative<detail::unset_change>(detail::change_accumulator_consumer::changes(_accumulator)[0]));
}

}} // namespace ant
