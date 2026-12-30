#include <ant/detail/changeset/change_coalescer.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <initializer_list>

#include <ant.testing/scene.hpp>
#include <ant/detail/changeset/change_accumulator.hpp>
#include <ant/detail/relation/relation_member.hpp>

#include "coalescer_fixture.hpp"

namespace ant::detail { namespace {

constexpr testing::scene_text enrollment_schema{"relation enrollment many:student many:course\n"};
using enrollment = testing::scene<enrollment_schema>::relation<"enrollment">;
using student = enrollment::first_role;
using course = enrollment::second_role;
using student_member = relation_member<enrollment, student>;
using course_member = relation_member<enrollment, course>;

template<testing::scene_text Text>
using enrollment_fixture = coalescer_fixture<testing::scene<enrollment_schema + Text>>;

using fresh_enrollment_fixture = enrollment_fixture<R"(
    entity alice
    entity bob
    entity math
    entity art
)">;

using enrolled_fixture = enrollment_fixture<R"(
    entity alice
    entity bob
    entity carol
    entity math
    entity art
    entity music
    link enrollment alice math
    link enrollment alice art
    link enrollment bob math
    link enrollment carol music
)">;

template<typename Member>
auto check_collection_update(const coalesced_changes& changes, entity owner, std::initializer_list<entity> inserts, std::initializer_list<entity> removes) -> void;

template<typename Member>
auto check_collection_update(const coalesced_changes& changes, entity owner, std::initializer_list<entity> inserts, std::initializer_list<entity> removes) -> void
{
    const auto& updates = changes.relation_many_end_changes;
    const auto it = std::ranges::find(updates, owner, &coalesced_relation_many_end_change::owner);
    REQUIRE_NE(it, updates.end());
    CHECK_EQ(it->relation_member, component_indexer::get<Member>());
    CHECK(std::ranges::is_permutation(it->inserts, inserts));
    CHECK(std::ranges::is_permutation(it->removes, removes));
    CHECK(it->update != nullptr);
}

TEST_CASE_FIXTURE(fresh_enrollment_fixture, "change_coalescer::coalesce: many-to-many links construct reciprocal collections without duplicate pairs")
{
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.art);
    coalescer.consume(accumulator);
    accumulator.emplace_link<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_link<enrollment, course, student>(entities.math, entities.bob);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 4);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    const auto alice = construct_member<student_member>(storage.schema, changes, entities.alice);
    const auto bob = construct_member<student_member>(storage.schema, changes, entities.bob);
    const auto math = construct_member<course_member>(storage.schema, changes, entities.math);
    const auto art = construct_member<course_member>(storage.schema, changes, entities.art);
    CHECK(std::ranges::is_permutation(alice.related, std::array{entities.math, entities.art}));
    CHECK(std::ranges::equal(bob.related, std::array{entities.math}));
    CHECK(std::ranges::is_permutation(math.related, std::array{entities.alice, entities.bob}));
    CHECK(std::ranges::equal(art.related, std::array{entities.alice}));
}

TEST_CASE_FIXTURE(fresh_enrollment_fixture, "change_coalescer::coalesce: many-to-many unlink suppresses only matching pending pairs in either order")
{
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.art);
    coalescer.consume(accumulator);
    accumulator.emplace_unlink<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_link<enrollment, course, student>(entities.art, entities.bob);
    auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_many_end_changes.empty());
    const auto alice = construct_member<student_member>(storage.schema, changes, entities.alice);
    const auto art = construct_member<course_member>(storage.schema, changes, entities.art);
    CHECK(std::ranges::equal(alice.related, std::array{entities.art}));
    CHECK(std::ranges::equal(art.related, std::array{entities.alice}));
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many links insert only new pairs into existing collections")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, course, student>(entities.art, entities.bob);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 2);
    check_collection_update<student_member>(changes, entities.bob, {entities.art}, {});
    check_collection_update<course_member>(changes, entities.art, {entities.bob}, {});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink removes a shared pair once and retains both collections")
{
    accumulator.emplace_unlink<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_unlink<enrollment, course, student>(entities.math, entities.alice);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_link<enrollment, student, course>(entities.alice, entities.math);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 2);
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.math});
    check_collection_update<course_member>(changes, entities.math, {}, {entities.alice});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink detaches only the emptied collection")
{
    accumulator.emplace_unlink<enrollment, course, student>(entities.art, entities.alice);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 1);
    CHECK_EQ(changes.entities.front().entity, entities.art);
    CHECK_EQ(changes.entities.front().logical_detach_components, component_bitset_of<course_member>());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 1);
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.art});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many unlink of an isolated pair detaches both memberships")
{
    accumulator.emplace_unlink<enrollment, student, course>(entities.carol, entities.music);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.entities.size(), 2);
    CHECK(changes.relation_one_end_changes.empty());
    CHECK(changes.relation_many_end_changes.empty());
    CHECK(std::ranges::is_permutation(changes.entities, std::array{entities.carol, entities.music}, {}, &coalesced_entity_change::entity));
    for (const auto& change : changes.entities)
    {
        CHECK_EQ(change.logical_detach_components, change.entity == entities.carol ? component_bitset_of<student_member>() : component_bitset_of<course_member>());
    }
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many replacement of the last link keeps the collection in place")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.art);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.math);
    const auto changes = coalesce();

    CHECK(changes.entities.empty());
    CHECK(changes.relation_one_end_changes.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 3);
    check_collection_update<student_member>(changes, entities.bob, {entities.art}, {entities.math});
    check_collection_update<course_member>(changes, entities.math, {}, {entities.bob});
    check_collection_update<course_member>(changes, entities.art, {entities.bob}, {});
}

TEST_CASE_FIXTURE(enrolled_fixture, "change_coalescer::coalesce: many-to-many destruction and explicit changes share one collection update")
{
    accumulator.emplace_link<enrollment, student, course>(entities.bob, entities.music);
    accumulator.emplace_unlink<enrollment, student, course>(entities.bob, entities.math);
    accumulator.emplace_destroy(entities.bob);
    accumulator.emplace_unlink<enrollment, student, course>(entities.alice, entities.math);
    accumulator.emplace_link<enrollment, student, course>(entities.carol, entities.math);
    const auto changes = coalesce();

    REQUIRE_EQ(changes.destroy_entities.size(), 1);
    CHECK_EQ(changes.destroy_entities.front().entity, entities.bob);
    CHECK(changes.entities.empty());
    REQUIRE_EQ(changes.relation_many_end_changes.size(), 3);
    check_collection_update<course_member>(changes, entities.math, {entities.carol}, {entities.alice, entities.bob});
    check_collection_update<student_member>(changes, entities.alice, {}, {entities.math});
    check_collection_update<student_member>(changes, entities.carol, {entities.math}, {});
}

}} // namespace ant::detail
