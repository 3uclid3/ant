#include <ant/schema.hpp>
#include <doctest/doctest.h>

#include <functional>
#include <memory>
#include <typeindex>
#include <utility>
#include <vector>

#include <ant.testing/component.hpp>

namespace ant { namespace {

using position = testing::component<0>;
using velocity = testing::component<1>;

struct family : rel<one<struct parent>, many<struct child>>
{};

using type_log = std::vector<std::type_index>;

struct recorder
{
    type_log& types;

    template<typename T>
    auto define() -> void;
};

template<typename T>
auto recorder::define() -> void
{
    types.emplace_back(typeid(T));
}

struct observer
{
    const type_log& source;
    std::vector<std::size_t>& counts;

    template<typename T>
    auto define() -> void;
};

template<typename T>
auto observer::define() -> void
{
    counts.push_back(source.size());
}

struct counter
{
    std::unique_ptr<int> value;
    int& result;

    counter(int initial, int& result);

    template<typename T>
    auto define() -> void;
};

counter::counter(int initial, int& result)
    : value(std::make_unique<int>(initial))
    , result(result)
{}

template<typename T>
auto counter::define() -> void
{
    result = ++*value;
}

struct component_only
{
    template<component T>
    auto define() -> void;
};

template<component T>
auto component_only::define() -> void
{}

struct finalizer
{
    std::move_only_function<void(const schema&)> callback;

    template<typename T>
    auto define() -> void;

    auto finalize(const schema& types) -> void;
};

template<typename T>
auto finalizer::define() -> void
{}

auto finalizer::finalize(const schema& types) -> void
{
    callback(types);
}

template<typename Stage>
concept can_extend = requires(Stage&& stage) {
    std::forward<Stage>(stage).template extend<component_only>();
};

using configuration = decltype(schema::configure().extend<component_only>());
static_assert(can_extend<configuration>);
static_assert(!can_extend<decltype(std::declval<configuration>().begin())>);
static_assert(!can_extend<decltype(std::declval<configuration>().define<position>())>);

TEST_CASE("schema extensions: configuration owns a move-only extension across registration and definitions")
{
    int result = 0;
    auto config = schema::configure().extend<counter>(10, result);

    auto builder = std::move(config).extend<component_only>().define<position>();
    CHECK_EQ(result, 11);
    builder.define<velocity>();
    CHECK_EQ(result, 12);
}

TEST_CASE("schema extensions: each definition visits extensions in registration order")
{
    type_log recorded;
    std::vector<std::size_t> counts;

    auto types = schema::configure().extend<recorder>(recorded).extend<observer>(recorded, counts).define<position>().define<velocity>().build();

    CHECK(types.is_defined<position>());
    CHECK(types.is_defined<velocity>());
    CHECK_EQ(recorded, (type_log{typeid(position), typeid(velocity)}));
    CHECK_EQ(counts, (std::vector<std::size_t>{1, 2}));
}

TEST_CASE("schema extensions: a relation is reported once without its internal components")
{
    type_log recorded;

    auto types = schema::configure().extend<recorder>(recorded).define<family>().build();

    CHECK(types.is_defined<family>());
    CHECK_EQ(types.component_count(), 2);
    CHECK_EQ(recorded, (type_log{typeid(family)}));
}

TEST_CASE("schema extensions: begin supports separate definitions with options")
{
    type_log recorded;
    auto builder = schema::configure().extend<recorder>(recorded).begin();

    builder.define_component<position>({.stride_per_block = 8});
    builder.define_relation<family>({});
    auto types = builder.build();

    CHECK_EQ(types.meta_of<position>().stride_per_block, 8);
    CHECK(types.is_defined<family>());
    CHECK_EQ(recorded, (type_log{typeid(position), typeid(family)}));
}

TEST_CASE("schema extensions: a component with options can start a chain")
{
    type_log recorded;
    auto builder = schema::configure().extend<recorder>(recorded).define_component<position>({.stride_per_block = 16}).define<velocity>();

    auto types = builder.build();

    CHECK_EQ(types.meta_of<position>().stride_per_block, 16);
    CHECK_EQ(recorded, (type_log{typeid(position), typeid(velocity)}));
}

TEST_CASE("schema extensions: a relation with options can start a chain")
{
    type_log recorded;
    auto builder = schema::configure().extend<recorder>(recorded).define_relation<family>({});

    builder.define<position>();
    auto types = builder.build();

    CHECK(types.is_defined<family>());
    CHECK_EQ(recorded, (type_log{typeid(family), typeid(position)}));
}

TEST_CASE("schema extensions: finalize sees the completed schema including options and relations")
{
    std::size_t stride = 0;
    auto builder = schema::configure().extend<finalizer>([&](const schema& types) {
                                          REQUIRE(types.is_defined<family>());
                                          REQUIRE(types.is_defined<position>());
                                          stride = types.meta_of<position>().stride_per_block;
                                      })
                       .begin();

    builder.define_component<position>({.stride_per_block = 8});
    builder.define<family>();
    CHECK_EQ(stride, 0);
    builder.build();
    CHECK_EQ(stride, 8);
}

TEST_CASE("schema extensions: finalize runs once in registration order across extensions without it")
{
    std::vector<int> order;
    auto types = schema::configure()
                     .extend<finalizer>([&](const schema&) { order.push_back(1); })
                     .extend<component_only>()
                     .extend<finalizer>([&](const schema&) { order.push_back(2); })
                     .define<position>()
                     .build();

    CHECK(types.is_defined<position>());
    CHECK_EQ(order, (std::vector<int>{1, 2}));
}

TEST_CASE("schema extensions: building an empty configuration still calls finalize")
{
    int calls = 0;
    auto types = schema::configure().extend<finalizer>([&](const schema& result) {
                                        CHECK(result.component_empty());
                                        CHECK(result.relation_empty());
                                        ++calls;
                                    })
                     .build();

    CHECK(types.component_empty());
    CHECK_EQ(calls, 1);
}

TEST_CASE("schema extensions: building an empty configuration skips define")
{
    type_log recorded;
    auto types = schema::configure().extend<recorder>(recorded).build();

    CHECK(types.component_empty());
    CHECK(recorded.empty());
}

TEST_CASE("schema extensions: configuration without extensions supports definitions")
{
    auto types = schema::configure().define<position>().build();

    CHECK(types.is_defined<position>());
}

}} // namespace ant
