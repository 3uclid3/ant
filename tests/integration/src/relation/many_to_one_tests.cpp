#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <span>
#include <thread>
#include <vector>

#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>

namespace ant { namespace {

using scene = testing::scene<R"(
    relation employment many:worker one:company
    entity alice
    entity bob
    entity carol
    entity office
    entity other
)">;
using employment = scene::relation<"employment">;
using worker = employment::first_role;
using company = employment::second_role;
using workers = query_of<join<employment, company>>;
using companies = query_of<join<employment, worker>>;

struct employment_fixture
{
    database db{scene::make_schema()};
    change_accumulator changes{db.schema()};
    const scene::entities entities = scene::setup(testing::database_scene_backend{db});

    auto flush() -> void;
    auto hire(entity person, entity employer) -> void;
    auto check_staff(entity employer, std::initializer_list<entity> expected) -> void;
    auto check_unemployed(entity person) -> void;
};

auto employment_fixture::flush() -> void
{
    db.flush(std::span{&changes, 1});
}

auto employment_fixture::hire(entity person, entity employer) -> void
{
    db.execute([&](changeset_of<link<employment>> cs) {
        cs.link<employment, worker, company>(person, employer);
    },
               changes);
}

auto employment_fixture::check_staff(entity employer, std::initializer_list<entity> expected) -> void
{
    REQUIRE(db.inspect().contains(employer));
    db.execute([&](companies employers, workers people) {
        auto row = employers.row(employer);
        if (expected.size() == 0)
        {
            CHECK_FALSE(row.has_value());
            return;
        }

        REQUIRE(row.has_value());
        std::vector<entity> actual;
        for (auto person : row->join<employment, worker>())
        {
            actual.push_back(person.entity());
        }
        CHECK(std::ranges::is_permutation(actual, expected));
        for (entity person : expected)
        {
            auto employee = people.row(person);
            REQUIRE(employee.has_value());
            CHECK_EQ((employee->join<employment, company>().entity()), employer);
        }
    });
}

auto employment_fixture::check_unemployed(entity person) -> void
{
    REQUIRE(db.inspect().contains(person));
    db.execute([&](workers people) { CHECK_FALSE(people.row(person).has_value()); });
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: both role orders produce reciprocal links at flush")
{
    hire(entities.alice, entities.office);
    db.execute([&](changeset_of<link<employment>> cs) {
        cs.link<employment, company, worker>(entities.office, entities.bob);
    },
               changes);

    check_staff(entities.office, {});
    check_unemployed(entities.alice);
    check_unemployed(entities.bob);
    flush();
    check_staff(entities.office, {entities.alice, entities.bob});
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: the first company wins without a reciprocal link to its competitor")
{
    hire(entities.alice, entities.office);
    hire(entities.alice, entities.other);
    flush();

    check_staff(entities.office, {entities.alice});
    check_staff(entities.other, {});
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: unlinking workers across flushes preserves the remaining staff until the last unlink")
{
    hire(entities.alice, entities.office);
    hire(entities.bob, entities.office);
    flush();

    db.execute([&](changeset_of<unlink<employment>> cs) {
        cs.unlink<employment, company, worker>(entities.office, entities.alice);
    },
               changes);
    flush();
    check_unemployed(entities.alice);
    check_staff(entities.office, {entities.bob});

    db.execute([&](changeset_of<unlink<employment>> cs) {
        cs.unlink<employment, worker, company>(entities.bob, entities.office);
    },
               changes);
    flush();
    check_unemployed(entities.bob);
    check_staff(entities.office, {});
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: reassignment updates both existing staff collections in one flush")
{
    hire(entities.alice, entities.office);
    hire(entities.bob, entities.office);
    hire(entities.carol, entities.other);
    flush();

    hire(entities.alice, entities.other);
    db.execute([&](changeset_of<unlink<employment>> cs) {
        cs.unlink<employment, worker, company>(entities.alice, entities.office);
    },
               changes);
    check_staff(entities.office, {entities.alice, entities.bob});
    check_staff(entities.other, {entities.carol});
    flush();
    check_staff(entities.office, {entities.bob});
    check_staff(entities.other, {entities.alice, entities.carol});
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: destroying a worker preserves coworkers")
{
    hire(entities.alice, entities.office);
    hire(entities.bob, entities.office);
    flush();

    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.alice); }, changes);
    flush();
    CHECK_FALSE(db.inspect().contains(entities.alice));
    check_staff(entities.office, {entities.bob});
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: destroying a company releases all its workers")
{
    hire(entities.alice, entities.office);
    hire(entities.bob, entities.office);
    flush();

    db.execute([&](changeset_of<destroy> cs) { cs.destroy(entities.office); }, changes);
    flush();
    CHECK_FALSE(db.inspect().contains(entities.office));
    check_unemployed(entities.alice);
    check_unemployed(entities.bob);
}

TEST_CASE_FIXTURE(employment_fixture, "many-to-one: span order resolves competing links recorded concurrently")
{
    std::array batch{change_accumulator{db.schema()}, change_accumulator{db.schema()}};
    auto record = [&](std::size_t index, entity employer) {
        db.execute([&](changeset_of<link<employment>> cs) {
            cs.link<employment, worker, company>(entities.alice, employer);
        },
                   batch[index]);
    };
    std::jthread second{record, 1, entities.other};
    std::jthread first{record, 0, entities.office};
    first.join();
    second.join();

    db.flush(batch);
    check_staff(entities.office, {entities.alice});
    check_staff(entities.other, {});
}

}} // namespace ant
