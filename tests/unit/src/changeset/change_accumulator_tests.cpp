#include <ant/detail/changeset/change_accumulator.hpp>
#include <doctest/doctest.h>

#include <array>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>
#include <ant/detail/changeset/change_accumulator_consumer.hpp>

#include "testing/expect_assert.hpp"
#include "testing/scene_store.hpp"

namespace ant::detail { namespace {

template<testing::scene_text Text>
struct fixture : scene_store<testing::scene<Text>>
{
    change_accumulator _accumulator{this->storage.schema};
};

using attach_fixture = fixture<R"(
    component 0 1
    entity target
    entity other
)">;

using env_fixture = fixture<"component 0 1">;

TEST_CASE_FIXTURE(env_fixture, "change_accumulator::schema: returns the original schema by reference")
{
    CHECK_EQ(&_accumulator.schema(), &storage.schema);
}

TEST_CASE_FIXTURE(fixture<"entity target">, "change_accumulator::emplace_destroy: emplace destroy change")
{
    _accumulator.emplace_destroy(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<destroy_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->entity, entities.target);
}

TEST_CASE_FIXTURE(attach_fixture, "change_accumulator::emplace_attach: emplace attach change with default ctor")
{
    _accumulator.emplace_attach<testing::component<0>>(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->entity, entities.target);
    CHECK_EQ(change->ctor.fn, nullptr);
    CHECK_EQ(change->ctor.meta, &storage.schema.meta_of<testing::component<0>>());
}

TEST_CASE_FIXTURE(attach_fixture, "change_accumulator::emplace_attach: emplace attach change with ctor with value")
{
    _accumulator.emplace_attach<testing::component<0>>(entities.target, 42u);

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->entity, entities.target);
    CHECK_NE(change->ctor.fn, nullptr);
    CHECK_EQ(change->ctor.meta, &storage.schema.meta_of<testing::component<0>>());
}

TEST_CASE("change_accumulator::emplace_attach: the first value wins for the same entity and component")
{
    using scene = testing::scene<"component 0\nentity target">;
    using component = testing::component<0>;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    std::array changes{change_accumulator{db.schema()}, change_accumulator{db.schema()}};

    changes[0].emplace_attach<component>(entities.target, 12u);
    SUBCASE("same accumulator")
    {
        changes[0].emplace_attach<component>(entities.target, 42u);
    }
    SUBCASE("separate accumulators")
    {
        changes[1].emplace_attach<component>(entities.target, 42u);
    }
    db.flush(changes);

    const auto* value = db.inspect().get<component>(entities.target);
    REQUIRE_NE(value, nullptr);
    CHECK_EQ(value->value, 12u);
}

TEST_CASE_FIXTURE(attach_fixture, "change_accumulator::emplace_attach: does not override pending attach change for different entity")
{
    _accumulator.emplace_attach<testing::component<0>>(entities.target);
    _accumulator.emplace_attach<testing::component<0>>(entities.other, 42u);

    REQUIRE_EQ(_accumulator.size(), 2u);

    const auto* first = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(first != nullptr);
    CHECK_EQ(first->entity, entities.target);

    const auto* second = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[1]);
    REQUIRE(second != nullptr);
    CHECK_EQ(second->entity, entities.other);
}

TEST_CASE_FIXTURE(attach_fixture, "change_accumulator::emplace_attach: does not override pending attach change for different component")
{
    _accumulator.emplace_attach<testing::component<0>>(entities.target);
    _accumulator.emplace_attach<testing::component<1>>(entities.target, 42u);

    REQUIRE_EQ(_accumulator.size(), 2u);

    const auto* first = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(first != nullptr);
    CHECK_EQ(first->ctor.meta, &storage.schema.meta_of<testing::component<0>>());

    const auto* second = std::get_if<attach_change>(&change_accumulator_consumer::changes(_accumulator)[1]);
    REQUIRE(second != nullptr);
    CHECK_EQ(second->ctor.meta, &storage.schema.meta_of<testing::component<1>>());
}

TEST_CASE_FIXTURE(fixture<"entity target 0">, "change_accumulator::emplace_detach: emplace detach change")
{
    _accumulator.emplace_detach<testing::component<0>>(entities.target);

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<detach_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->entity, entities.target);
    CHECK_EQ(change->meta, &storage.schema.meta_of<testing::component<0>>());
}

#if ANT_ASSERT_ENABLED
TEST_CASE("change_accumulator::emplace_link: rejects self-links in both role orders")
{
    using relationships = testing::scene<R"(
        relation assignment one:driver one:vehicle
        relation parenthood one:parent many:child
        relation employment many:worker one:company
        relation enrollment many:student many:course
        entity target
    )">;
    auto [storage, entities] = scene_store<relationships>{};
    change_accumulator changes{storage.schema};

    auto check = [&]<typename Rel>() {
        using first = typename Rel::first_role;
        using second = typename Rel::second_role;
        testing::expect_assert([&] { changes.emplace_link<Rel, first, second>(entities.target, entities.target); }, "first != second");
        testing::expect_assert([&] { changes.emplace_link<Rel, second, first>(entities.target, entities.target); }, "first != second");
        CHECK(changes.empty());
    };

    SUBCASE("one-to-one") { check.operator()<relationships::relation<"assignment">>(); }
    SUBCASE("one-to-many") { check.operator()<relationships::relation<"parenthood">>(); }
    SUBCASE("many-to-one") { check.operator()<relationships::relation<"employment">>(); }
    SUBCASE("many-to-many") { check.operator()<relationships::relation<"enrollment">>(); }
}
#endif

TEST_CASE_FIXTURE(env_fixture, "change_accumulator::emplace_set: emplace set env change with default ctor")
{
    _accumulator.emplace_set<testing::component<0>>();

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<set_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->ctor.fn, nullptr);
    CHECK_EQ(change->ctor.meta, &storage.schema.meta_of<testing::component<0>>());
}

TEST_CASE_FIXTURE(env_fixture, "change_accumulator::emplace_set: emplace set env change with ctor with value")
{
    _accumulator.emplace_set<testing::component<0>>(42u);

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<set_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_NE(change->ctor.fn, nullptr);
    CHECK_EQ(change->ctor.meta, &storage.schema.meta_of<testing::component<0>>());
}

TEST_CASE("change_accumulator::emplace_set: the first value wins for the same environment component")
{
    using component = testing::component<0>;
    database db{testing::scene<"component 0">::make_schema()};
    std::array changes{change_accumulator{db.schema()}, change_accumulator{db.schema()}};

    changes[0].emplace_set<component>(12u);
    SUBCASE("same accumulator")
    {
        changes[0].emplace_set<component>(42u);
    }
    SUBCASE("separate accumulators")
    {
        changes[1].emplace_set<component>(42u);
    }
    db.flush(changes);

    const auto* value = db.inspect().get_env<component>();
    REQUIRE_NE(value, nullptr);
    CHECK_EQ(value->value, 12u);
}

TEST_CASE_FIXTURE(env_fixture, "change_accumulator::emplace_set: does not override pending set change for different component")
{
    _accumulator.emplace_set<testing::component<0>>();
    _accumulator.emplace_set<testing::component<1>>(42u);

    REQUIRE_EQ(_accumulator.size(), 2u);

    const auto* first = std::get_if<set_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(first != nullptr);
    CHECK_EQ(first->ctor.meta, &storage.schema.meta_of<testing::component<0>>());

    const auto* second = std::get_if<set_change>(&change_accumulator_consumer::changes(_accumulator)[1]);
    REQUIRE(second != nullptr);
    CHECK_EQ(second->ctor.meta, &storage.schema.meta_of<testing::component<1>>());
}

TEST_CASE_FIXTURE(env_fixture, "change_accumulator::emplace_unset: emplace unset change")
{
    _accumulator.emplace_unset<testing::component<0>>();

    REQUIRE_EQ(_accumulator.size(), 1u);

    const auto* change = std::get_if<unset_change>(&change_accumulator_consumer::changes(_accumulator)[0]);
    REQUIRE(change != nullptr);

    CHECK_EQ(change->meta, &storage.schema.meta_of<testing::component<0>>());
}

}} // namespace ant::detail
