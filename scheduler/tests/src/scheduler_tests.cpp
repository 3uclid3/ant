#include <ant/scheduler.hpp>
#include <doctest/doctest.h>

#include <cstddef>
#include <meta>
#include <type_traits>

#include <ant.testing/component.hpp>
#include <ant.testing/doctest.hpp>
#include <ant.testing/scene.hpp>
#include <ant/assert.hpp>
#include <ant/database.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/query.hpp>
#include <ant/stage.hpp>

namespace ant { namespace {

static_assert(!std::is_constructible_v<scheduler::stage_handle, scheduler&, std::size_t, std::size_t>);
static_assert(!std::is_constructible_v<scheduler::system_handle, scheduler&, std::size_t, std::size_t, std::size_t>);

struct fixture
{
    database _db{testing::scene<"component 0 1 2 3">::make_schema()};
    scheduler _scheduler{_db};
};

// Compilation does not yet use dependencies, so inspect the recorded edges directly.
constexpr auto dense_schedules = [] consteval {
    for (auto member : std::meta::nonstatic_data_members_of(^^scheduler, std::meta::access_context::unchecked()))
    {
        if (std::meta::identifier_of(member) == "_dense_schedules")
        {
            return member;
        }
    }
    throw "Missing scheduler storage";
}();

struct restore_assert_handler
{
    ~restore_assert_handler();
};

restore_assert_handler::~restore_assert_handler()
{
    testing::install_default_assert_handler();
}

TEST_CASE_FIXTURE(fixture, "scheduler::system_handle::after: repeated registration returns the same stage for dependencies")
{
    auto target = _scheduler.stage<struct schedule, struct stage>().add([](env_of<testing::component<0>*>) {});
    auto prerequisite = _scheduler.stage<schedule, stage>().add([](env_of<testing::component<0>*>) {});

    CHECK_EQ(&target.after(prerequisite), &target);

    const auto& stages = _scheduler.[:dense_schedules:].front().stages;
    REQUIRE_EQ(stages.size(), 1);
    REQUIRE_EQ(stages.front().systems.size(), 2);
    const auto& dependencies = stages.front().systems.front().dependencies;
    REQUIRE_EQ(dependencies.size(), 1);
    CHECK_EQ(dependencies.front(), 1);
}

TEST_CASE_FIXTURE(fixture, "scheduler::system_handle::after: rejects unrelated handles without changing the compiled stage")
{
    int calls = 0;
    auto local = _scheduler.stage<struct schedule, struct stage>();
    auto target = local.add([&](env_of<testing::component<0>*>) { ++calls; });
    auto prerequisite = local.add([](env_of<testing::component<0>*>) {});
    target.after(prerequisite);

    auto check_rejected = [&](const scheduler::system_handle& other) {
        _scheduler.compile<schedule>();
        int assertions = 0;
        {
            restore_assert_handler restore;
            set_assert_handler([&](auto, auto, auto) { ++assertions; });
            target.after(other);
        }
        CHECK_EQ(assertions, ANT_ASSERT_ENABLED);

        const auto& dependencies = _scheduler.[:dense_schedules:].front().stages.front().systems.front().dependencies;
        REQUIRE_EQ(dependencies.size(), 1);
        CHECK_EQ(dependencies.front(), 1);
        _scheduler.execute<schedule>();
        CHECK_EQ(calls, 1);
    };

    auto system = [](env_of<testing::component<0>*>) {};
    SUBCASE("another scheduler with the same schedule and stage")
    {
        scheduler other{_db};
        check_rejected(other.stage<schedule, stage>().add(system));
    }
    SUBCASE("another schedule with the same local stage index")
    {
        check_rejected(_scheduler.stage<struct other_schedule, stage>().add(system));
    }
    SUBCASE("another stage in the same schedule")
    {
        check_rejected(_scheduler.stage<schedule, struct other_stage>().add(system));
    }
}

TEST_CASE_FIXTURE(fixture, "scheduler::stage_handle::add: permits the same system type in different stages")
{
    auto system = [](env_of<testing::component<0>>) {};

    CHECK_NOTHROW(_scheduler.stage<struct schedule, struct stage0>().add(system));
    CHECK_NOTHROW(_scheduler.stage<struct schedule, struct stage1>().add(system));
}

TEST_CASE_FIXTURE(fixture, "scheduler::stage: infers the schedule from the stage")
{
    struct schedule
    {
        struct stage : stage_of<schedule>
        {
        };
    };

    int called = 0;
    _scheduler.stage<schedule::stage>().add([&called](env_of<testing::component<0>*>) { ++called; });
    _scheduler.compile<schedule>();

    _scheduler.execute<schedule>();

    CHECK_EQ(called, 1);
}

TEST_CASE_FIXTURE(fixture, "scheduler::stage: fills a sparse slot for a schedule first registered on another scheduler")
{
    scheduler second{_db};
    int first_a = 0;
    int second_b = 0;
    int second_a = 0;

    _scheduler.stage<struct schedule_a, struct stage>().add([&](env_of<testing::component<0>*>) { ++first_a; });
    second.stage<struct schedule_b, stage>().add([&](env_of<testing::component<0>*>) { ++second_b; });
    second.stage<schedule_a, stage>().add([&](env_of<testing::component<0>*>) { ++second_a; });

    _scheduler.compile<schedule_a>();
    second.compile<schedule_b>();
    second.compile<schedule_a>();

    _scheduler.execute<schedule_a>();
    CHECK_EQ(first_a, 1);
    CHECK_EQ(second_b, 0);
    CHECK_EQ(second_a, 0);

    second.execute<schedule_b>();
    CHECK_EQ(second_b, 1);
    CHECK_EQ(second_a, 0);

    second.execute<schedule_a>();
    CHECK_EQ(first_a, 1);
    CHECK_EQ(second_b, 1);
    CHECK_EQ(second_a, 1);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: empty schedule does nothing")
{
    _scheduler.stage<struct schedule, struct stage>();
    _scheduler.compile<struct schedule>();

    CHECK_NOTHROW(_scheduler.execute<struct schedule>());
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: invokes a registered system exactly once")
{
    int called = 0;

    _scheduler.stage<struct schedule, struct stage>().add([&called](env_of<testing::component<0>*>) { ++called; });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();

    CHECK_EQ(called, 1);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: skips a system when a required env component is missing")
{
    int called = 0;

    _scheduler.stage<struct schedule, struct stage>().add([&called](env_of<testing::component<0>>) { ++called; });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();

    CHECK_EQ(called, 0);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: invokes every registered system")
{
    bool stage0_system0_called = false;
    bool stage0_system1_called = false;
    bool stage1_system0_called = false;

    _scheduler.stage<struct schedule, struct stage0>().add([&stage0_system0_called](env_of<testing::component<0>*>) { stage0_system0_called = true; });
    _scheduler.stage<struct schedule, struct stage0>().add([&stage0_system1_called](env_of<testing::component<0>*>) { stage0_system1_called = true; });
    _scheduler.stage<struct schedule, struct stage1>().add([&stage1_system0_called](env_of<testing::component<0>*>) { stage1_system0_called = true; });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();

    CHECK(stage0_system0_called);
    CHECK(stage0_system1_called);
    CHECK(stage1_system0_called);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: runs stages in registration order")
{
    int order = 0;

    _scheduler.stage<struct schedule, struct stage0>().add([&order](env_of<testing::component<0>*>) { CHECK_EQ(order, 0); ++order; });
    _scheduler.stage<struct schedule, struct stage0>().add([&order](env_of<testing::component<0>*>) { CHECK_EQ(order, 1); ++order; });
    _scheduler.stage<struct schedule, struct stage1>().add([&order](env_of<testing::component<0>*>) { CHECK_EQ(order, 2); ++order; });
    _scheduler.stage<struct schedule, struct stage1>().add([&order](env_of<testing::component<0>*>) { CHECK_EQ(order, 3); ++order; });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();

    CHECK_EQ(order, 4);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: recompiles after adding a system")
{
    int system_called = 0;
    _scheduler.stage<struct schedule, struct stage0>().add([&system_called](env_of<testing::component<0>*>) { ++system_called; });
    _scheduler.compile<struct schedule>();
    _scheduler.execute<struct schedule>();

    int system2_called = 0;
    _scheduler.stage<struct schedule, struct stage0>().add([&system2_called](env_of<testing::component<0>*>) { ++system2_called; });
    _scheduler.compile<struct schedule>();
    _scheduler.execute<struct schedule>();

    CHECK_EQ(system_called, 2);
    CHECK_EQ(system2_called, 1);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: flushes changes into the database")
{
    _scheduler.stage<struct schedule, struct stage0>().add([](changeset_of<set_env<testing::component<0>>> cs) {
        cs.set_env<testing::component<0>>(42);
    });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();

    const testing::component<0>* c = _db.inspect().get_env<testing::component<0>>();
    REQUIRE_NE(c, nullptr);
    CHECK_EQ(c->value, 42);
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: exposes earlier-stage changes to later stage")
{
    _scheduler.stage<struct schedule, struct stage0>().add([](changeset_of<set_env<testing::component<0>>> cs) {
        cs.set_env<testing::component<0>>(42);
    });
    _scheduler.stage<struct schedule, struct stage1>().add([](env_of<testing::component<0>*> env) {
        const testing::component<0>* c = env.get<testing::component<0>>();
        REQUIRE_NE(c, nullptr);
        CHECK_EQ(c->value, 42);
    });
    _scheduler.compile<struct schedule>();

    _scheduler.execute<struct schedule>();
}

TEST_CASE_FIXTURE(fixture, "scheduler::execute: runs only the selected schedule")
{
    int schedule0_calls = 0;
    int schedule1_calls = 0;

    _scheduler.stage<struct schedule0, struct stage>().add([&schedule0_calls](env_of<testing::component<0>*>) { ++schedule0_calls; });
    _scheduler.stage<struct schedule1, struct stage>().add([&schedule1_calls](env_of<testing::component<0>*>) { ++schedule1_calls; });
    _scheduler.compile<struct schedule0>();
    _scheduler.compile<struct schedule1>();

    _scheduler.execute<struct schedule0>();

    CHECK_EQ(schedule0_calls, 1);
    CHECK_EQ(schedule1_calls, 0);
}

}} // namespace ant
