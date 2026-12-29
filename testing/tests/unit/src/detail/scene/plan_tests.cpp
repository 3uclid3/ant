#include <ant.testing/detail/scene/plan.hpp>
#include <doctest/doctest.h>

#include <ant.testing/scene_error.hpp>
#include <ant.testing/scene_text.hpp>

namespace ant::testing::detail::scene { namespace {

constexpr scene_text linked{"entity a\nentity b\nlink family a b"};
constexpr scene_text declared{"relation family one:parent many:child\n"};

TEST_CASE("scene plan: a declared relation resolves a link")
{
    CHECK_NOTHROW(validate_relations<declared + linked>());
}

TEST_CASE("scene plan: links reject unknown relations")
{
    CHECK_THROWS_AS(validate_relations<linked>(), scene_error);
}

TEST_CASE("scene plan: a component declaration needs no entity")
{
    constexpr auto data = plan<"component 7 2">::data;
    CHECK_EQ(data.count, 0);
    CHECK(data.components.empty());
    REQUIRE_EQ(data.indices.size(), 2);
    CHECK_EQ(data.indices[0], 7);
    CHECK_EQ(data.indices[1], 2);
}

}} // namespace ant::testing::detail::scene
