#include <doctest/doctest.h>

#include <algorithm>
#include <initializer_list>
#include <span>
#include <vector>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

using scene = testing::scene<R"(
    relation enrollment many:student many:course
    entity alice
    entity bob
    entity math
    entity art
)">;
using enrollment = scene::relation<"enrollment">;
using student = enrollment::first_role;
using course = enrollment::second_role;

struct enrollment_fixture
{
    database db{scene::make_schema()};
    change_accumulator changes{db.schema()};
    const scene::entities entities = scene::setup(testing::database_scene_backend{db});

    auto flush() -> void;
    auto enroll(entity person, entity subject) -> void;
    auto withdraw(entity person, entity subject) -> void;
    auto setup_shared_course() -> void;

    template<typename Role>
    auto check_related(entity owner, std::initializer_list<entity> expected) -> void;
};

auto enrollment_fixture::flush() -> void
{
    db.flush(std::span{&changes, 1});
}

auto enrollment_fixture::enroll(entity person, entity subject) -> void
{
    db.execute([&](changeset_of<link<enrollment>> cs) {
        cs.link<enrollment, student, course>(person, subject);
    },
               changes);
}

auto enrollment_fixture::withdraw(entity person, entity subject) -> void
{
    db.execute([&](changeset_of<unlink<enrollment>> cs) {
        cs.unlink<enrollment, course, student>(subject, person);
    },
               changes);
}

auto enrollment_fixture::setup_shared_course() -> void
{
    enroll(entities.alice, entities.math);
    enroll(entities.alice, entities.art);
    enroll(entities.bob, entities.math);
    flush();
}

template<typename Role>
auto enrollment_fixture::check_related(entity owner, std::initializer_list<entity> expected) -> void
{
    REQUIRE(db.inspect().contains(owner));
    db.execute([&](query_of<join<enrollment, Role>> owners) {
        auto row = owners.row(owner);
        if (expected.size() == 0)
        {
            CHECK_FALSE(row.has_value());
            return;
        }

        REQUIRE(row.has_value());
        std::vector<entity> actual;
        for (auto related : row->template join<enrollment, Role>())
        {
            actual.push_back(related.entity());
        }
        CHECK(std::ranges::is_permutation(actual, expected));
    });
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: shared links become visible in both directions at flush")
{
    enroll(entities.alice, entities.math);
    enroll(entities.alice, entities.art);
    enroll(entities.bob, entities.math);
    check_related<course>(entities.alice, {});
    check_related<student>(entities.math, {});

    flush();
    check_related<course>(entities.alice, {entities.math, entities.art});
    check_related<course>(entities.bob, {entities.math});
    check_related<student>(entities.math, {entities.alice, entities.bob});
    check_related<student>(entities.art, {entities.alice});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: adding a pair to existing collections is idempotent across flushes")
{
    setup_shared_course();
    enroll(entities.bob, entities.art);
    db.execute([&](changeset_of<link<enrollment>> cs) {
        cs.link<enrollment, course, student>(entities.art, entities.bob);
    },
               changes);
    flush();
    enroll(entities.bob, entities.art);
    flush();

    check_related<course>(entities.bob, {entities.math, entities.art});
    check_related<student>(entities.art, {entities.alice, entities.bob});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: unlink dominates a repeated link without removing other pairs")
{
    setup_shared_course();
    withdraw(entities.alice, entities.math);
    enroll(entities.alice, entities.math);
    check_related<course>(entities.alice, {entities.math, entities.art});
    check_related<student>(entities.math, {entities.alice, entities.bob});

    flush();
    check_related<course>(entities.alice, {entities.art});
    check_related<student>(entities.math, {entities.bob});
    check_related<course>(entities.bob, {entities.math});
    check_related<student>(entities.art, {entities.alice});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: removing the final pair leaves both endpoints alive and reusable")
{
    enroll(entities.alice, entities.math);
    flush();
    withdraw(entities.alice, entities.math);
    flush();
    check_related<course>(entities.alice, {});
    check_related<student>(entities.math, {});

    enroll(entities.alice, entities.math);
    flush();
    check_related<course>(entities.alice, {entities.math});
    check_related<student>(entities.math, {entities.alice});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: replacing a student's only course updates both rosters in one flush")
{
    setup_shared_course();
    withdraw(entities.bob, entities.math);
    enroll(entities.bob, entities.art);
    flush();

    check_related<course>(entities.bob, {entities.art});
    check_related<student>(entities.math, {entities.alice});
    check_related<student>(entities.art, {entities.alice, entities.bob});
    check_related<course>(entities.alice, {entities.math, entities.art});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: destroying a student removes them from every course")
{
    setup_shared_course();
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.alice); }, changes);
    flush();

    CHECK_FALSE(db.inspect().contains(entities.alice));
    check_related<student>(entities.art, {});
    check_related<student>(entities.math, {entities.bob});
    check_related<course>(entities.bob, {entities.math});
}

TEST_CASE_FIXTURE(enrollment_fixture, "many-to-many: destroying a course removes it from every student")
{
    setup_shared_course();
    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.math); }, changes);
    flush();

    CHECK_FALSE(db.inspect().contains(entities.math));
    check_related<course>(entities.bob, {});
    check_related<course>(entities.alice, {entities.art});
    check_related<student>(entities.art, {entities.alice});
}

}} // namespace ant
