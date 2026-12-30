#include <doctest/doctest.h>

#include <array>
#include <span>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

constexpr testing::scene_text base_scene{R"(
    relation assignment one:driver one:vehicle
    entity person
    entity car
    entity spare
)"};
using scene = testing::scene<base_scene>;
using assigned_scene = testing::scene<base_scene + testing::scene_text{"link assignment person car"}>;
using assignment = scene::relation<"assignment">;
using driver = assignment::first_role;
using vehicle = assignment::second_role;
using drivers = query_of<join<assignment, vehicle>>;
using vehicles = query_of<join<assignment, driver>>;

template<typename Scene>
struct assignment_fixture
{
    database db{Scene::make_schema()};
    batch changes{db.schema()};

    const typename Scene::entities entities = Scene::setup(testing::database_scene_backend{db});

    auto assign(entity person, entity car) -> void;
    auto flush() -> void;
    auto check_assigned(entity person, entity car) -> void;
    auto check_unassigned(entity person, entity car) -> void;
};

template<typename Scene>
auto assignment_fixture<Scene>::assign(entity person, entity car) -> void
{
    db.execute(
        [&](changeset_of<link<assignment>> cs) {
            cs.link<assignment, driver, vehicle>(person, car);
        },
        changes);
}

template<typename Scene>
auto assignment_fixture<Scene>::flush() -> void
{
    db.flush(std::span{&changes, 1});
}

template<typename Scene>
auto assignment_fixture<Scene>::check_assigned(entity person, entity car) -> void
{
    db.execute([&](drivers people, vehicles cars) {
        auto person_row = people.row(person);
        auto car_row = cars.row(car);
        REQUIRE(person_row.has_value());
        REQUIRE(car_row.has_value());
        CHECK_EQ((person_row->join<assignment, vehicle>().entity()), car);
        CHECK_EQ((car_row->join<assignment, driver>().entity()), person);
    });
}

template<typename Scene>
auto assignment_fixture<Scene>::check_unassigned(entity person, entity car) -> void
{
    db.execute([&](drivers people, vehicles cars) {
        CHECK_FALSE(people.row(person).has_value());
        CHECK_FALSE(cars.row(car).has_value());
    });
}

TEST_CASE_FIXTURE(assignment_fixture<scene>, "one-to-one: linking becomes visible in both directions at flush")
{
    assign(entities.person, entities.car);
    check_unassigned(entities.person, entities.car);
    flush();
    check_assigned(entities.person, entities.car);
}

TEST_CASE_FIXTURE(assignment_fixture<assigned_scene>, "one-to-one: unlinking leaves both entities alive")
{
    db.execute(
        [&](changeset_of<unlink<assignment>> cs) {
            cs.unlink<assignment, driver, vehicle>(entities.person, entities.car);
        },
        changes);
    check_assigned(entities.person, entities.car);
    flush();

    CHECK(db.inspect().contains(entities.person));
    CHECK(db.inspect().contains(entities.car));
    check_unassigned(entities.person, entities.car);
}

TEST_CASE_FIXTURE(assignment_fixture<assigned_scene>, "one-to-one: reassignment releases the previous vehicle in the same flush")
{
    db.execute(
        [&](changeset_of<unlink<assignment>, link<assignment>> cs) {
            cs.unlink<assignment, driver, vehicle>(entities.person, entities.car);
            cs.link<assignment, driver, vehicle>(entities.person, entities.spare);
        },
        changes);
    check_assigned(entities.person, entities.car);
    flush();

    check_assigned(entities.person, entities.spare);
    db.execute([&](vehicles cars) {
        CHECK_FALSE(cars.row(entities.car).has_value());
    });
}

TEST_CASE_FIXTURE(assignment_fixture<assigned_scene>, "one-to-one: destroying the driver releases the surviving vehicle")
{
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.person); }, changes);
    check_assigned(entities.person, entities.car);
    flush();

    CHECK_FALSE(db.inspect().contains(entities.person));
    REQUIRE(db.inspect().contains(entities.car));
    db.execute([&](vehicles cars) {
        CHECK_FALSE(cars.row(entities.car).has_value());
    });
}

TEST_CASE_FIXTURE(assignment_fixture<assigned_scene>, "one-to-one: destroying the vehicle releases the surviving driver")
{
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.car); }, changes);
    check_assigned(entities.person, entities.car);
    flush();

    CHECK_FALSE(db.inspect().contains(entities.car));
    REQUIRE(db.inspect().contains(entities.person));
    db.execute([&](drivers people) {
        CHECK_FALSE(people.row(entities.person).has_value());
    });
}

using paired_scene = testing::scene<base_scene + testing::scene_text{R"(
    entity colleague
    link assignment person car
    link assignment colleague spare
)"}>;

TEST_CASE_FIXTURE(assignment_fixture<paired_scene>, "one-to-one: swapping two assignments updates all four endpoints")
{
    db.execute(
        [&](changeset_of<unlink<assignment>> cs) {
            cs.unlink<assignment, driver, vehicle>(entities.person, entities.car);
            cs.unlink<assignment, driver, vehicle>(entities.colleague, entities.spare);
        },
        changes);
    assign(entities.person, entities.spare);
    assign(entities.colleague, entities.car);
    flush();

    check_assigned(entities.person, entities.spare);
    check_assigned(entities.colleague, entities.car);
}

TEST_CASE_FIXTURE(assignment_fixture<scene>, "one-to-one: destroying the winner keeps a competing link rejected across batches")
{
    std::array batches{batch{db.schema()}, batch{db.schema()}};
    db.execute(
        [&](changeset_of<link<assignment>> cs) {
            cs.link<assignment, driver, vehicle>(entities.person, entities.car);
        },
        batches[0]);
    db.execute(
        [&](changeset_of<link<assignment>, destroy> cs) {
            cs.link<assignment, driver, vehicle>(entities.person, entities.spare);
            cs.destroy(entities.car);
        },
        batches[1]);
    db.flush(batches);

    CHECK_FALSE(db.inspect().contains(entities.car));
    CHECK(db.inspect().contains(entities.person));
    CHECK(db.inspect().contains(entities.spare));
    check_unassigned(entities.person, entities.spare);
}

}} // namespace ant
