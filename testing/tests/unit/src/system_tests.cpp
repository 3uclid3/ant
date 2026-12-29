#include <ant.testing/system.hpp>
#include <doctest/doctest.h>

#include <ant.testing/scene.hpp>

namespace ant::testing { namespace {

using sample = scene<"component 1 2">;

TEST_CASE("system_fixture: set_env default constructs each environment component")
{
    system_fixture fixture{sample::make_schema()};
    fixture.set_env<component<1>, component<2>>();

    CHECK_EQ(fixture.get_env<component<1>>().value, 1);
    CHECK_EQ(fixture.get_env<component<2>>().value, 2);
}

TEST_CASE("system_fixture: set_env stores supplied environment values")
{
    system_fixture fixture{sample::make_schema()};
    const component<1> first{17};
    fixture.set_env(first, component<2>{42});

    CHECK_EQ(fixture.get_env<component<1>>().value, 17);
    CHECK_EQ(fixture.get_env<component<2>>().value, 42);
}

TEST_CASE("system_fixture: get_env returns a mutable reference to the stored value")
{
    system_fixture fixture{sample::make_schema()};
    fixture.set_env<component<1>>();

    fixture.get_env<component<1>>().value = 42;

    CHECK_EQ(fixture.get_env<component<1>>().value, 42);
}

TEST_CASE("system_fixture: create_entity attaches default constructed components")
{
    system_fixture fixture{sample::make_schema()};
    const auto e = fixture.create_entity<component<1>, component<2>>();

    CHECK(fixture.contains(e));
    CHECK(fixture.has<component<1>>(e));
    REQUIRE_NE(fixture.get<component<1>>(e), nullptr);
    REQUIRE_NE(fixture.get<component<2>>(e), nullptr);
    CHECK_EQ(fixture.get<component<1>>(e)->value, 1);
    CHECK_EQ(fixture.get<component<2>>(e)->value, 2);
}

TEST_CASE("system_fixture: create_entity attaches supplied component values")
{
    system_fixture fixture{sample::make_schema()};
    const component<1> first{17};
    const auto e = fixture.create_entity(first, component<2>{42});

    REQUIRE_NE(fixture.get<component<1>>(e), nullptr);
    REQUIRE_NE(fixture.get<component<2>>(e), nullptr);
    CHECK_EQ(fixture.get<component<1>>(e)->value, 17);
    CHECK_EQ(fixture.get<component<2>>(e)->value, 42);
}

TEST_CASE("system_fixture: an empty entity exists without components")
{
    system_fixture fixture{sample::make_schema()};
    const auto e = fixture.create_entity();

    CHECK(fixture.contains(e));
    CHECK_FALSE(fixture.has<component<1>>(e));
    CHECK_EQ(fixture.get<component<1>>(e), nullptr);
}

TEST_CASE("system_fixture: executing a default constructed system flushes environment changes")
{
    using system = decltype([](changeset_of<set_env<component<1>>> cs) {
        cs.set_env<component<1>>(42);
    });
    system_fixture fixture{sample::make_schema()};

    fixture.execute<system>();

    CHECK_EQ(fixture.get_env<component<1>>().value, 42);
}

TEST_CASE("system_fixture: executing a supplied system flushes deferred attachments before returning")
{
    system_fixture fixture{sample::make_schema()};
    const auto e = fixture.create_entity();

    fixture.execute([&](changeset_of<attach<component<1>>> cs) {
        cs.attach<component<1>>(e, 42);
        CHECK_FALSE(fixture.has<component<1>>(e));
    });

    REQUIRE_NE(fixture.get<component<1>>(e), nullptr);
    CHECK_EQ(fixture.get<component<1>>(e)->value, 42);
}

}} // namespace ant::testing
