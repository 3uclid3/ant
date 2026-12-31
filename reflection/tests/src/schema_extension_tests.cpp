#include <ant/reflection/schema_extension.hpp>
#include <doctest/doctest.h>

#include <meta>

#include <ant/component/component_index.hpp>
#include <ant/reflection/registry.hpp>
#include <ant/reflection/type.hpp>
#include <ant/rel.hpp>
#include <ant/relation/relation_index.hpp>

namespace ant::reflection { namespace {

struct position
{
    float x;
};

struct colony;
struct colonist;
struct affiliation : rel<one<colony>, many<colonist>>
{};

struct fixture
{
    registry types;
    schema_extension extension{types};
};

TEST_CASE_FIXTURE(fixture, "reflection::schema_extension::define: registers the component descriptor")
{
    extension.define<position>();

    REQUIRE_EQ(types.components().size(), 1);
    const component& entry = types.components().front();
    CHECK_EQ(entry.index(), component_indexer::get<position>());
    CHECK_EQ(&entry.type(), &type_of<position>);
    CHECK(types.relations().empty());
}

TEST_CASE_FIXTURE(fixture, "reflection::schema_extension::define: registers both roles in one relation descriptor")
{
    extension.define<affiliation>();

    REQUIRE_EQ(types.relations().size(), 1);
    const relation& entry = types.relations().front();
    CHECK_EQ(entry.index(), relation_indexer::get<affiliation>());
    CHECK_EQ(entry.name(), "affiliation");
    CHECK_EQ(entry.full_name(), std::meta::display_string_of(^^affiliation));
    CHECK_EQ(entry.end(relation_end::first).name, "colony");
    CHECK_EQ(entry.end(relation_end::first).full_name, std::meta::display_string_of(^^colony));
    CHECK_EQ(entry.end(relation_end::first).cardinality, cardinality::one);
    CHECK_EQ(entry.end(relation_end::second).name, "colonist");
    CHECK_EQ(entry.end(relation_end::second).full_name, std::meta::display_string_of(^^colonist));
    CHECK_EQ(entry.end(relation_end::second).cardinality, cardinality::many);
}

TEST_CASE_FIXTURE(fixture, "reflection::schema_extension::define: keeps internal memberships out of the component list")
{
    extension.define<position>();
    extension.define<affiliation>();

    REQUIRE_EQ(types.components().size(), 1);
    CHECK_EQ(&types.components().front().type(), &type_of<position>);
}

TEST_CASE_FIXTURE(fixture, "reflection::schema_extension: a second extension appends to the existing registry")
{
    struct velocity
    {};

    extension.define<position>();
    extension.define<affiliation>();

    schema_extension second{types};
    second.define<velocity>();

    REQUIRE_EQ(types.components().size(), 2);
    CHECK_EQ(&types.components()[0].type(), &type_of<position>);
    CHECK_EQ(&types.components()[1].type(), &type_of<velocity>);
    REQUIRE_EQ(types.relations().size(), 1);
    CHECK_EQ(types.relations().front().index(), relation_indexer::get<affiliation>());
}

}} // namespace ant::reflection
