#include <ant/schema.hpp>
#include <doctest/doctest.h>

#include <algorithm>
#include <utility>

#include <ant.testing/component.hpp>

namespace ant { namespace {

TEST_CASE("schema::builder::define: store relation metadata correctly")
{
    struct role_first;
    struct role_second;
    struct relation : rel<one<struct role_first>, many<struct role_second>>
    {};

    schema built_schema = schema::builder()
                              .define<relation>()
                              .build();

    CHECK_EQ(built_schema.component_count(), 2);
    CHECK(built_schema.is_defined<relation>());
    CHECK(built_schema.is_defined<detail::relation_member<relation, struct role_first>>());
    CHECK(built_schema.is_defined<detail::relation_member<relation, struct role_second>>());
}

TEST_CASE("schema: moving a sparse schema preserves relation metadata and reverse membership lookup")
{
    struct parent;
    struct child;
    struct omitted : rel<one<parent>, many<child>>
    {};
    struct family : rel<one<parent>, many<child>>
    {};
    const auto gap = relation_indexer::get<omitted>();
    auto types = schema::builder{}.define<family>().build();
    schema moved = std::move(types);

    using parents = detail::relation_member<family, parent>;
    using children = detail::relation_member<family, child>;
    CHECK_EQ(moved.relation_count(), 1);
    CHECK_EQ(moved.relation_range(), relation_indexer::get<family>() + 1);
    CHECK_FALSE(moved.is_relation_defined(gap));
    CHECK_EQ(moved.component_count(), 2);
    CHECK_EQ(moved.component_range(), std::max(component_indexer::get<parents>(), component_indexer::get<children>()) + 1);
    CHECK_EQ(moved.relation_member_component_bitset(), component_bitset_of<parents, children>());

    const auto& meta = moved.meta_of<family>();
    CHECK_EQ(meta.index, relation_indexer::get<family>());
    CHECK_EQ(meta.first.cardinality, cardinality::one);
    CHECK_EQ(meta.second.cardinality, cardinality::many);
    CHECK_EQ(meta.first.relation_member, component_indexer::get<parents>());
    CHECK_EQ(meta.second.relation_member, component_indexer::get<children>());
    CHECK_EQ(&moved.relation_from_member(meta.first.relation_member), &meta);
    CHECK_EQ(&moved.relation_from_member(meta.second.relation_member), &meta);
}

TEST_CASE_TEMPLATE("schema::builder::define: store component metadata correctly", T, testing::component<24>, testing::component<42>)
{
    schema::builder builder;
    builder.define<T>();

    schema built_schema = builder.build();

    REQUIRE(built_schema.is_defined<T>());
    const auto& meta = built_schema.meta_of<T>();

    CHECK_EQ(meta.index, component_indexer::get<T>());
    CHECK_EQ(meta.size, sizeof(T));
    CHECK_EQ(meta.alignment, alignof(T));
    CHECK_EQ(meta.stride, component_meta::default_stride<T>);
    CHECK_EQ(meta.stride_per_block, component_meta::default_stride_per_block<T>);
#if ANT_COMPONENT_NAME_ENABLED
    CHECK_EQ(meta.name, component_name_of<T>());
#endif
}

TEST_CASE("schema::builder::define: override component options")
{
    using T = testing::component<42>;

    schema::builder builder;
    builder.define_component<T>({.stride_per_block = 8});

    schema built_schema = builder.build();

    REQUIRE(built_schema.is_defined<T>());
    const auto& meta = built_schema.meta_of<T>();

    CHECK_EQ(meta.stride_per_block, 8);
}

TEST_CASE("schema::builder::build: empty ")
{
    schema::builder builder;
    schema built_schema = builder.build();
    CHECK(built_schema.component_empty());
}

}} // namespace ant
