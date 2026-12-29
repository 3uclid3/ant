#include <ant.testing/detail/scene/parser.hpp>
#include <doctest/doctest.h>

#include <cstddef>
#include <limits>
#include <string>
#include <string_view>

#include <ant.testing/scene_error.hpp>
#include <ant/rel.hpp>

namespace ant::testing::detail::scene::parser { namespace {

TEST_CASE("scene parser: token consumes one word at a time across horizontal whitespace")
{
    std::string_view line = " \t alice  \t7=42\r";
    CHECK_EQ(token(line), "alice");
    CHECK_EQ(token(line), "7=42");
    CHECK(token(line).empty());
    CHECK(line.empty());
}

TEST_CASE("scene parser: number accepts the largest representable component value")
{
    constexpr auto maximum = std::numeric_limits<std::size_t>::max();
    CHECK_EQ(number(std::to_string(maximum)), maximum);
}

TEST_CASE("scene parser: number rejects overflow")
{
    const auto overflow = std::to_string(std::numeric_limits<std::size_t>::max()) + "0";
    CHECK_THROWS_AS(number(overflow), scene_error);
}

TEST_CASE("scene parser: number requires a complete unsigned decimal token")
{
    for (const auto* text : {"", "-1", "+1", "0x10", "3.5", "42x"})
    {
        CAPTURE(text);
        CHECK_THROWS_AS(number(text), scene_error);
    }
}

TEST_CASE("scene parser: component declarations and attachments register each index once")
{
    const auto result = parse("entity a 3\ncomponent 3 7 7\ncomponent 2\nentity b 2");
    REQUIRE_EQ(result.indices.size(), 3);
    CHECK_EQ(result.indices[0], 3);
    CHECK_EQ(result.indices[1], 7);
    CHECK_EQ(result.indices[2], 2);
    CHECK_EQ(result.components.size(), 2);
}

TEST_CASE("scene parser: component declarations require an index")
{
    CHECK_THROWS_AS(parse("component   "), scene_error);
}

TEST_CASE("scene parser: only entity declarations can assign component values")
{
    CHECK_THROWS_AS(parse("component 1 2=42"), scene_error);
}

TEST_CASE("scene parser: parse_entity assigns explicit and default values in declaration order")
{
    description result;
    parse_entity("alice 7=0 2 0=42", result);

    REQUIRE_EQ(result.names.size(), 1);
    CHECK_EQ(result.names.front(), "alice");
    REQUIRE_EQ(result.components.size(), 3);
    CHECK_EQ(result.components[0].index, 7);
    CHECK_EQ(result.components[0].value, 0);
    CHECK_EQ(result.components[1].index, 2);
    CHECK_EQ(result.components[1].value, 2);
    CHECK_EQ(result.components[2].index, 0);
    CHECK_EQ(result.components[2].value, 42);
}

TEST_CASE("scene parser: component ownership follows entity indices including componentless entities")
{
    description result;
    parse_entity("alice 2", result);
    parse_entity("bob", result);
    parse_entity("carol 2=9", result);

    REQUIRE_EQ(result.components.size(), 2);
    CHECK_EQ(result.components[0].owner, 0);
    CHECK_EQ(result.components[1].owner, 2);
}

TEST_CASE("scene parser: parse_entity requires a name")
{
    description result;
    CHECK_THROWS_AS(parse_entity(" \t", result), scene_error);
}

TEST_CASE("scene parser: parse_entity rejects a repeated entity name")
{
    description result;
    parse_entity("alice", result);
    CHECK_THROWS_AS(parse_entity("alice 1", result), scene_error);
}

TEST_CASE("scene parser: parse_entity rejects repeated component indices on one entity")
{
    description result;
    CHECK_THROWS_AS(parse_entity("alice 2 1 02=42", result), scene_error);
}

TEST_CASE("scene parser: parse_entity rejects malformed component assignments")
{
    for (const auto* line : {"alice =42", "alice 1=", "alice 1=2=3"})
    {
        CAPTURE(line);
        description result;
        CHECK_THROWS_AS(parse_entity(line, result), scene_error);
    }
}

TEST_CASE("scene parser: parse_relation preserves role names and cardinalities in source order")
{
    constexpr std::string_view line = "employment_2 many:_worker one:company";
    description result;
    parse_relation(line, line, result);

    REQUIRE_EQ(result.relations.size(), 1);
    const auto& relation = result.relations.front();
    CHECK_EQ(relation.name.view(line), "employment_2");
    CHECK_EQ(relation.first.role.view(line), "_worker");
    CHECK_EQ(relation.first.count, cardinality::many);
    CHECK_EQ(relation.second.role.view(line), "company");
    CHECK_EQ(relation.second.count, cardinality::one);
}

TEST_CASE("scene parser: parse_relation rejects malformed identifiers")
{
    for (const std::string_view line : {"2jobs one:a many:b", "jobs one: many:b", "jobs one:a many:b-c"})
    {
        CAPTURE(line);
        description result;
        CHECK_THROWS_AS(parse_relation(line, line, result), scene_error);
    }
}

TEST_CASE("scene parser: parse_endpoint rejects unknown cardinalities")
{
    constexpr std::string_view text = "single:owner";
    CHECK_THROWS_AS(parse_endpoint(text, text), scene_error);
}

TEST_CASE("scene parser: parse_relation requires exactly two endpoints")
{
    for (const std::string_view line : {"jobs one:a", "jobs one:a many:b one:c"})
    {
        CAPTURE(line);
        description result;
        CHECK_THROWS_AS(parse_relation(line, line, result), scene_error);
    }
}

TEST_CASE("scene parser: parse_relation rejects the same role at both ends")
{
    constexpr std::string_view line = "family one:person many:person";
    description result;
    CHECK_THROWS_AS(parse_relation(line, line, result), scene_error);
}

TEST_CASE("scene parser: a relation name cannot be redeclared with different roles")
{
    CHECK_THROWS_AS(parse("relation jobs one:a many:b\nrelation jobs many:c many:d"), scene_error);
}

TEST_CASE("scene parser: parse_link resolves endpoints in link order")
{
    constexpr std::string_view line = "family bob alice";
    description result;
    parse_entity("alice", result);
    parse_entity("bob", result);
    parse_link(line, line, result);

    REQUIRE_EQ(result.links.size(), 1);
    CHECK_EQ(result.links.front().first, 1);
    CHECK_EQ(result.links.front().second, 0);
}

TEST_CASE("scene parser: link endpoints must be declared before use")
{
    CHECK_THROWS_AS(parse("entity alice\nlink family alice bob\nentity bob"), scene_error);
}

TEST_CASE("scene parser: links cannot target the same entity at both ends")
{
    CHECK_THROWS_AS(parse("entity alice\nlink family alice alice"), scene_error);
}

TEST_CASE("scene parser: links require exactly two entities")
{
    CHECK_THROWS_AS(parse("entity a\nlink jobs a"), scene_error);
    CHECK_THROWS_AS(parse("entity a\nentity b\nentity c\nlink jobs a b c"), scene_error);
}

TEST_CASE("scene parser: source offsets refer to the full scene across blank lines and CRLF")
{
    constexpr std::string_view source =
        "\r\n  relation family one:parent many:child\r\n"
        "entity a\r\n\tentity b\r\n  \r\nlink family a b";
    const auto result = parse(source);

    REQUIRE_EQ(result.relations.size(), 1);
    REQUIRE_EQ(result.links.size(), 1);
    CHECK_EQ(result.relations.front().name.offset, source.find("family"));
    CHECK_EQ(result.relations.front().second.role.view(source), "child");
    CHECK_EQ(result.links.front().name.offset, source.rfind("family"));
    CHECK_EQ(result.links.front().name.view(source), "family");
}

TEST_CASE("scene parser: unknown commands are rejected")
{
    CHECK_THROWS_AS(parse("entity a\nattach a 0"), scene_error);
}

}} // namespace ant::testing::detail::scene::parser
