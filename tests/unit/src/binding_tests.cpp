#include <ant/binding.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <span>
#include <type_traits>
#include <vector>

#include <ant.testing/component.hpp>
#include <ant.testing/database_scene_backend.hpp>
#include <ant.testing/scene.hpp>
#include <ant/database.hpp>
#include <ant/detail/relation/rel_member.hpp>
#include <ant/relation/relation_bitset.hpp>

namespace ant { namespace {

template<testing::scene_text Text>
struct binding_fixture
{
    using scene = testing::scene<Text>;

    binding_fixture();

    template<typename T>
    auto set_environment(unsigned value = T::index) -> void;

    database db{scene::make_schema()};
    batch pending = db.make_batch();
};

template<testing::scene_text Text>
binding_fixture<Text>::binding_fixture()
{
    scene::setup(testing::database_scene_backend{db});
}

template<testing::scene_text Text>
template<typename T>
auto binding_fixture<Text>::set_environment(unsigned value) -> void
{
    db.execute([&](changeset_of<set_env<T>> cs) { cs.template set_env<T>(value); }, pending);
    db.flush(std::span{&pending, 1});
}

using env_fixture = binding_fixture<"component 0 1">;

using relationships = testing::scene<R"(
    relation parenthood one:parent many:child
    relation employment many:worker one:company
)">;
using parenthood = relationships::relation<"parenthood">;
using employment = relationships::relation<"employment">;
using child = parenthood::second_role;
using company = employment::second_role;
using children_membership = detail::rel_member<parenthood, parenthood::first_role>;
using company_membership = detail::rel_member<employment, employment::first_role>;

TEST_CASE("binding_descriptor::ctor: default is invalid")
{
    binding_descriptor bd;
    CHECK_FALSE(bd.is_valid());
}

TEST_CASE("binding_descriptor::describe: changeset with attach")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<attach<testing::component<0>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK_EQ(bd.changeset.attaches, component_bitset_of<testing::component<0>>());
    CHECK(bd.changeset.detaches.none());

    CHECK(bd.changeset.sets.none());
    CHECK(bd.changeset.unsets.none());

    CHECK_FALSE(bd.changeset.create);
    CHECK_FALSE(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: changeset with detach")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<detach<testing::component<0>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.changeset.attaches.none());
    CHECK_EQ(bd.changeset.detaches, component_bitset_of<testing::component<0>>());

    CHECK(bd.changeset.sets.none());
    CHECK(bd.changeset.unsets.none());

    CHECK_FALSE(bd.changeset.create);
    CHECK_FALSE(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: link alone is a valid changeset capability")
{
    const auto bd = binding_descriptor::describe<decltype([](changeset_of<link<parenthood>>) {})>();

    CHECK(bd.is_valid());
    CHECK(bd.changeset.is_valid());
    CHECK_EQ(bd.changeset.links, relation_bitset_of<parenthood>());
    CHECK(bd.changeset.unlinks.none());
    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());
}

TEST_CASE("binding_descriptor::describe: unlink alone is a valid changeset capability")
{
    const auto bd = binding_descriptor::describe<decltype([](changeset_of<unlink<parenthood>>) {})>();

    CHECK(bd.is_valid());
    CHECK(bd.changeset.is_valid());
    CHECK_EQ(bd.changeset.unlinks, relation_bitset_of<parenthood>());
    CHECK(bd.changeset.links.none());
    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());
}

TEST_CASE("binding_descriptor::describe: link and unlink track distinct relationship types alongside component changes")
{
    using changes = changeset_of<link<parenthood>, unlink<employment>, attach<testing::component<0>>>;
    const auto bd = binding_descriptor::describe<decltype([](changes) {})>();

    CHECK_EQ(bd.changeset.attaches, component_bitset_of<testing::component<0>>());
    CHECK_EQ(bd.changeset.links, relation_bitset_of<parenthood>());
    CHECK_EQ(bd.changeset.unlinks, relation_bitset_of<employment>());
}

TEST_CASE("binding_descriptor::describe: changeset with set_env")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<set_env<testing::component<0>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());

    CHECK_EQ(bd.changeset.sets, component_bitset_of<testing::component<0>>());
    CHECK(bd.changeset.unsets.none());

    CHECK_FALSE(bd.changeset.create);
    CHECK_FALSE(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: changeset with unset_env")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<unset_env<testing::component<0>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());

    CHECK(bd.changeset.sets.none());
    CHECK_EQ(bd.changeset.unsets, component_bitset_of<testing::component<0>>());

    CHECK_FALSE(bd.changeset.create);
    CHECK_FALSE(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: changeset with create")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<create>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());

    CHECK(bd.changeset.sets.none());
    CHECK(bd.changeset.unsets.none());

    CHECK(bd.changeset.create);
    CHECK_FALSE(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: changeset with destroy")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](changeset_of<destroy>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.changeset.attaches.none());
    CHECK(bd.changeset.detaches.none());

    CHECK(bd.changeset.sets.none());
    CHECK(bd.changeset.unsets.none());

    CHECK_FALSE(bd.changeset.create);
    CHECK(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: changeset with all operations")
{
    using changes = changeset_of<
        attach<testing::component<0>>,
        detach<testing::component<1>>,
        set_env<testing::component<2>>,
        unset_env<testing::component<3>>,
        create,
        destroy>;

    binding_descriptor bd = binding_descriptor::describe<decltype([](changes) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.env.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK_EQ(bd.changeset.attaches, component_bitset_of<testing::component<0>>());
    CHECK_EQ(bd.changeset.detaches, component_bitset_of<testing::component<1>>());

    CHECK_EQ(bd.changeset.sets, component_bitset_of<testing::component<2>>());
    CHECK_EQ(bd.changeset.unsets, component_bitset_of<testing::component<3>>());

    CHECK(bd.changeset.create);
    CHECK(bd.changeset.destroy);
}

TEST_CASE("binding_descriptor::describe: env with readonly components")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](env_of<const testing::component<0>, const testing::component<1>*>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.changeset.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK_EQ(bd.env.reads, component_bitset_of<testing::component<0>, testing::component<1>>());
    CHECK(bd.env.writes.none());
}

TEST_CASE("binding_descriptor::describe: env with write components")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](env_of<testing::component<0>, testing::component<1>*>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.changeset.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK(bd.env.reads.none());
    CHECK_EQ(bd.env.writes, component_bitset_of<testing::component<0>, testing::component<1>>());
}

TEST_CASE("binding_descriptor::describe: env with read and write components")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](env_of<const testing::component<0>, testing::component<1>*>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.changeset.is_valid());
    CHECK_FALSE(bd.queries.is_valid());

    CHECK_EQ(bd.env.reads, component_bitset_of<testing::component<0>>());
    CHECK_EQ(bd.env.writes, component_bitset_of<testing::component<1>>());
}

TEST_CASE("binding_descriptor::describe: query with read, write and excluded components")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](query_of<const testing::component<0>, testing::component<1>*, exclude<testing::component<2>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.changeset.is_valid());
    CHECK_FALSE(bd.env.is_valid());

    CHECK_EQ(bd.queries.reads, component_bitset_of<testing::component<0>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<1>>());
    CHECK_EQ(bd.queries.excludes, component_bitset_of<testing::component<2>>());
}

TEST_CASE("binding_descriptor::describe: a join alone is a valid query")
{
    using families = query_of<join<parenthood, child>>;
    const auto bd = binding_descriptor::describe<decltype([](families) {})>();

    CHECK(bd.is_valid());
    CHECK(bd.queries.is_valid());
    CHECK_EQ(bd.queries.reads, component_bitset_of<children_membership>());
    CHECK(bd.queries.writes.none());
}

TEST_CASE("binding_descriptor::describe: joined required and optional components preserve their access modes")
{
    using families = query_of<join<parenthood, child, const testing::component<0>, testing::component<1>, const testing::component<2>*, testing::component<3>*>>;
    const auto bd = binding_descriptor::describe<decltype([](families) {})>();

    CHECK_EQ(bd.queries.reads, component_bitset_of<children_membership, testing::component<0>, testing::component<2>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<1>, testing::component<3>>());
}

TEST_CASE("binding_descriptor::describe: nested joins aggregate access and exclusions with the root query")
{
    using employer = join<employment, company, const testing::component<4>, testing::component<5>, exclude<const testing::component<6>>>;
    using families = query_of<const testing::component<0>, exclude<testing::component<1>>, join<parenthood, child, testing::component<2>, exclude<testing::component<3>>, employer>>;
    const auto bd = binding_descriptor::describe<decltype([](families) {})>();

    CHECK_EQ(bd.queries.reads, component_bitset_of<children_membership, company_membership, testing::component<0>, testing::component<4>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<2>, testing::component<5>>());
    CHECK_EQ(bd.queries.excludes, component_bitset_of<testing::component<1>, testing::component<3>, testing::component<6>>());
}

TEST_CASE("binding_descriptor::describe: sibling joins contribute access alongside a second query")
{
    using people = query_of<join<parenthood, child, const testing::component<0>>, join<employment, company, testing::component<1>>>;
    using other = query_of<testing::component<2>>;
    const auto bd = binding_descriptor::describe<decltype([](people, other) {})>();

    CHECK_EQ(bd.queries.reads, component_bitset_of<children_membership, company_membership, testing::component<0>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<1>, testing::component<2>>());
}

TEST_CASE("binding_descriptor::describe: aggregates multiple queries")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](
                                                                      query_of<const testing::component<0>, testing::component<1>, exclude<testing::component<2>>>,
                                                                      query_of<const testing::component<3>*, testing::component<4>*, exclude<testing::component<5>>>) {})>();
    CHECK(bd.is_valid());
    CHECK_FALSE(bd.changeset.is_valid());
    CHECK_FALSE(bd.env.is_valid());

    CHECK_EQ(bd.queries.reads, component_bitset_of<testing::component<0>, testing::component<3>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<1>, testing::component<4>>());
    CHECK_EQ(bd.queries.excludes, component_bitset_of<testing::component<2>, testing::component<5>>());
}

TEST_CASE("binding_descriptor::describe: combines changeset, env and queries")
{
    binding_descriptor bd = binding_descriptor::describe<decltype([](
                                                                      changeset_of<attach<testing::component<0>>>,
                                                                      env_of<const testing::component<1>, testing::component<2>>,
                                                                      query_of<const testing::component<3>, testing::component<4>, exclude<testing::component<5>>>) {})>();
    CHECK(bd.is_valid());
    CHECK(bd.changeset.is_valid());
    CHECK(bd.env.is_valid());
    CHECK(bd.queries.is_valid());

    CHECK_EQ(bd.changeset.attaches, component_bitset_of<testing::component<0>>());
    CHECK_EQ(bd.env.reads, component_bitset_of<testing::component<1>>());
    CHECK_EQ(bd.env.writes, component_bitset_of<testing::component<2>>());
    CHECK_EQ(bd.queries.reads, component_bitset_of<testing::component<3>>());
    CHECK_EQ(bd.queries.writes, component_bitset_of<testing::component<4>>());
    CHECK_EQ(bd.queries.excludes, component_bitset_of<testing::component<5>>());
}

TEST_CASE_FIXTURE(env_fixture, "binding::invoke: invokes the function")
{
    bool called = false;
    auto sys = [&called](env_of<testing::component<0>>) {
        called = true;
    };

    auto b = db.bind(sys);
    b.invoke(pending);

    CHECK(called);
}

TEST_CASE_FIXTURE(env_fixture, "binding::is_ready: false when a required env component is missing")
{
    auto b = db.bind([](env_of<testing::component<0>>) {});

    CHECK_FALSE(b.is_ready());
}

TEST_CASE_FIXTURE(env_fixture, "binding::is_ready: true when all required env components are set")
{
    set_environment<testing::component<0>>();
    set_environment<testing::component<1>>();

    auto b = db.bind([](env_of<testing::component<0>, const testing::component<1>>) {});

    CHECK(b.is_ready());
}

TEST_CASE_FIXTURE(env_fixture, "binding::is_ready: false when any required env component is missing")
{
    set_environment<testing::component<0>>();

    auto b = db.bind([](env_of<testing::component<0>, const testing::component<1>>) {});

    CHECK_FALSE(b.is_ready());
}

TEST_CASE_FIXTURE(env_fixture, "binding::is_ready: true when an optional env component is missing")
{
    auto b = db.bind([](env_of<testing::component<0>*>) {});

    CHECK(b.is_ready());
}

TEST_CASE_FIXTURE(binding_fixture<"component 1 2\nentity initial 0">, "binding::invoke: supplies arguments in declared order")
{
    set_environment<testing::component<2>>(2);

    bool called = false;
    auto b = db.bind([&called](query_of<const testing::component<0>> query, changeset_of<set_env<testing::component<1>>> changes, env_of<testing::component<2>> env) {
        CHECK_EQ(std::distance(query.begin(), query.end()), 1u);
        changes.set_env<testing::component<1>>(1);
        env.get<testing::component<2>>().value = 42;
        called = true;
    });

    b.invoke(pending);

    CHECK(called);
    CHECK_FALSE(db.inspect().has_env<testing::component<1>>());
    db.flush(std::span{&pending, 1});
    REQUIRE(db.inspect().has_env<testing::component<1>>());
    CHECK_EQ(db.inspect().get_env<testing::component<1>>()->value, 1u);
    CHECK_EQ(db.inspect().get_env<testing::component<2>>()->value, 42u);
}

TEST_CASE_FIXTURE(env_fixture, "basic_binding: forwards supplied lifecycle arguments before injected arguments")
{
    bool called = false;
    using component = testing::component<0>;
    db.on_attach<component>([&called](entity, component& supplied, env_of<component*> env) {
        CHECK_EQ(supplied.value, 42u);
        CHECK_FALSE(env.has<component>());
        called = true;
    });

    db.execute([](changeset_of<create, attach<component>> cs) { cs.attach<component>(cs.create(), 42); }, pending);
    db.flush(std::span{&pending, 1});

    CHECK(called);
}

TEST_CASE_FIXTURE(env_fixture, "binding::invoke: changeset writes into the provided batch")
{
    auto b = db.bind([](changeset_of<set_env<testing::component<0>>> changes) {
        changes.set_env<testing::component<0>>(42);
    });

    b.invoke(pending);

    CHECK_FALSE(db.inspect().has_env<testing::component<0>>());
    db.flush(std::span{&pending, 1});
    REQUIRE(db.inspect().has_env<testing::component<0>>());
    CHECK_EQ(db.inspect().get_env<testing::component<0>>()->value, 42u);
}

TEST_CASE_FIXTURE(env_fixture, "binding::invoke: env writes through to the registry")
{
    set_environment<testing::component<0>>(1);

    auto b = db.bind([](env_of<testing::component<0>> env) {
        env.get<testing::component<0>>().value = 42;
    });

    b.invoke(pending);

    CHECK_EQ(db.inspect().get_env<testing::component<0>>()->value, 42u);
}

TEST_CASE_FIXTURE(binding_fixture<"entity initial 0">, "binding::invoke: compiles query on first invocation")
{
    std::size_t row_count = 0;

    auto b = db.bind([&row_count](query_of<const testing::component<0>> query) {
        row_count = std::distance(query.begin(), query.end());
    });

    b.invoke(pending);

    CHECK_EQ(row_count, 1u);
}

TEST_CASE_FIXTURE(binding_fixture<"component 1\nentity initial 0">, "binding::invoke: recompiles cached query after catalog epoch changes")
{
    std::size_t row_count = 0;

    auto b = db.bind([&row_count](query_of<const testing::component<0>> query) {
        row_count = std::distance(query.begin(), query.end());
    });

    b.invoke(pending);
    REQUIRE_EQ(row_count, 1u);

    testing::scene<"entity added 0 1">::setup(testing::database_scene_backend{db});
    b.invoke(pending);

    CHECK_EQ(row_count, 2u);
}

TEST_CASE("binding::invoke: cached nested joins follow link changes between invocations")
{
    using scene = testing::scene<R"(
        relation parenthood one:parent many:child
        entity root
        entity middle
        entity first
        entity second
    )">;
    using parent = parenthood::first_role;
    using families = query_of<join<parenthood, child, join<parenthood, child>>>;
    database db{scene::make_schema()};
    const auto entities = scene::setup(testing::database_scene_backend{db});
    batch changes = db.make_batch();
    std::size_t root_count = 0;
    std::vector<entity> leaves;
    auto collect = db.bind([&](families roots) {
        root_count = 0;
        leaves.clear();
        for (auto root : roots)
        {
            ++root_count;
            CHECK_EQ(root.entity(), entities.root);
            for (auto branch : root.join<parenthood, child>())
            {
                CHECK_EQ(branch.entity(), entities.middle);
                for (auto leaf : branch.join<parenthood, child>())
                {
                    leaves.push_back(leaf.entity());
                }
            }
        }
    });
    collect.invoke(changes);
    CHECK_EQ(root_count, 0u);
    CHECK(leaves.empty());

    db.execute(
        [&](changeset_of<link<parenthood>> cs) {
            cs.link<parenthood, parent, child>(entities.root, entities.middle);
            cs.link<parenthood, parent, child>(entities.middle, entities.first);
        },
        changes);
    db.flush(std::span{&changes, 1});
    collect.invoke(changes);
    CHECK_EQ(root_count, 1u);
    CHECK_EQ(leaves, std::vector{entities.first});

    db.execute(
        [&](changeset_of<link<parenthood>> cs) {
            cs.link<parenthood, parent, child>(entities.middle, entities.second);
        },
        changes);
    db.flush(std::span{&changes, 1});
    collect.invoke(changes);
    CHECK_EQ(root_count, 1u);
    CHECK(std::ranges::is_permutation(leaves, std::array{entities.first, entities.second}));

    db.execute(
        [&](changeset_of<unlink<parenthood>> cs) {
            cs.unlink<parenthood, parent, child>(entities.middle, entities.first);
            cs.unlink<parenthood, parent, child>(entities.middle, entities.second);
        },
        changes);
    db.flush(std::span{&changes, 1});
    collect.invoke(changes);
    CHECK_EQ(root_count, 0u);
    CHECK(leaves.empty());
}

TEST_CASE_FIXTURE(env_fixture, "binding::invoke: supports move-only callable state")
{
    int value = 0;
    auto b = db.bind([state = std::make_unique<int>(0), &value](env_of<testing::component<0>*>) mutable {
        value = ++*state;
    });

    b.invoke(pending);
    CHECK_EQ(value, 1);

    b.invoke(pending);
    CHECK_EQ(value, 2);
}

TEST_CASE_FIXTURE(env_fixture, "binding: is movable and non-copyable")
{
    static_assert(std::is_move_constructible_v<binding>);
    static_assert(std::is_move_assignable_v<binding>);
    static_assert(!std::is_copy_constructible_v<binding>);
    static_assert(!std::is_copy_assignable_v<binding>);

    int calls = 0;
    auto source = db.bind([&calls](env_of<testing::component<0>*>) {
        ++calls;
    });

    binding moved(std::move(source));
    moved.invoke(pending);

    auto assigned = db.bind([](env_of<testing::component<0>*>) {});
    assigned = std::move(moved);
    assigned.invoke(pending);

    CHECK_EQ(calls, 2);
}

}} // namespace ant
