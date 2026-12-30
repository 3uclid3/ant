#include <ant/env.hpp>
#include <doctest/doctest.h>

#include <type_traits>

#include <ant.testing/component.hpp>
#include <ant.testing/scene.hpp>
#include <ant.testing/system.hpp>

namespace ant { namespace {

static_assert(!std::is_constructible_v<env_of<testing::component<0>>, detail::env_registry&>);

struct fixture : testing::system_fixture
{
    fixture();
};

fixture::fixture()
    : system_fixture(testing::scene<"component 0 1 2 3 4">::make_schema())
{
    set_env<testing::component<0>, testing::component<1>, testing::component<2>, testing::component<3>>();
}

TEST_CASE_FIXTURE(fixture, "env::get: readonly component")
{
    _database.execute([](env_of<const testing::component<0>, const testing::component<1>> env) {
        CHECK_EQ(env.get<testing::component<0>>().value, 0);
        CHECK_EQ(env.get<testing::component<1>>().value, 1);
    });
}

TEST_CASE_FIXTURE(fixture, "env::get: write component")
{
    _database.execute([](env_of<testing::component<2>, testing::component<3>> env) {
        env.get<testing::component<2>>().value = 42;
        env.get<testing::component<3>>().value = 24;
    });

    CHECK_EQ(get_env<testing::component<2>>().value, 42);
    CHECK_EQ(get_env<testing::component<3>>().value, 24);
}

TEST_CASE_FIXTURE(fixture, "env::get: optional readonly component")
{
    _database.execute([](env_of<const testing::component<2>*, const testing::component<3>*, const testing::component<4>*> env) {
        CHECK_NE(env.get<testing::component<2>>(), nullptr);
        CHECK_NE(env.get<testing::component<3>>(), nullptr);
        CHECK_EQ(env.get<testing::component<4>>(), nullptr);

        CHECK_EQ(env.get<testing::component<2>>()->value, 2);
        CHECK_EQ(env.get<testing::component<3>>()->value, 3);
    });
}

TEST_CASE_FIXTURE(fixture, "env::get: optional write component")
{
    _database.execute([](env_of<testing::component<2>*, testing::component<3>*, testing::component<4>*> env) {
        CHECK_NE(env.get<testing::component<2>>(), nullptr);
        CHECK_NE(env.get<testing::component<3>>(), nullptr);
        CHECK_EQ(env.get<testing::component<4>>(), nullptr);

        env.get<testing::component<2>>()->value = 42;
        env.get<testing::component<3>>()->value = 24;
    });

    CHECK_EQ(get_env<testing::component<2>>().value, 42);
    CHECK_EQ(get_env<testing::component<3>>().value, 24);
}

TEST_CASE_FIXTURE(fixture, "env::has: returns true for set optional component")
{
    _database.execute([](env_of<testing::component<3>*, testing::component<4>*> env) {
        CHECK(env.has<testing::component<3>>());
        CHECK_FALSE(env.has<testing::component<4>>());
    });
}

}} // namespace ant
