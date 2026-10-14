#include <ant/detail/query/compiled_query.hpp>
#include <doctest/doctest.h>

#include <iterator>

#include <ant.testing/component.hpp>
#include <ant.testing/schema.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/entity_registry.hpp>
#include <ant/query.hpp>

#include "../store/entity_creator.hpp"

namespace ant { namespace detail { namespace {

struct fixture
{
    schema _schema{testing::make_indexed_schema<4>()};
    entity_registry _entity_registry;
    catalog _catalog{_schema};
    entity_creator _creator{_schema, _entity_registry, _catalog};
};

TEST_CASE_FIXTURE(fixture, "query_compiler::compile: supports sequential query construction")
{
    const entity e = _creator.create_entity<0>();
    const entity _ = _creator.create_entity<0, 1>();

    using signature = query_signature<testing::component<0>, exclude<testing::component<1>>>;

    compiled_query<signature> cq;
    cq.compile(_catalog);

    query query = cq.query();
    CHECK(query.row(e).has_value());
    CHECK_EQ(std::distance(query.begin(), query.end()), 1u);
}

TEST_CASE_FIXTURE(fixture, "query_compiler::recompile: recompiles query when catalog changes")
{
    using signature = query_signature<testing::component<0>>;

    const entity _ = _creator.create_entity<0>();

    compiled_query<signature> cq;
    cq.compile(_catalog);

    const auto epoch = cq.epoch();

    const entity _ = _creator.create_entity<0, 1>();

    cq.compile(_catalog);

    CHECK_NE(cq.epoch(), epoch);
}

}}} // namespace ant::detail
