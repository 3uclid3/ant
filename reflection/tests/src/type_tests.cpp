#include <ant/reflection/type.hpp>
#include <doctest/doctest.h>

#include <concepts>
#include <meta>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>

#include <ant/reflection/const_value_ref.hpp>
#include <ant/reflection/field.hpp>
#include <ant/reflection/for_each_field.hpp>

namespace ant::reflection { namespace {

struct vec2
{
    float x;
    float y;
};

struct position
{
    vec2 vec;
};

template<typename T>
struct wrapper
{};

TEST_CASE("reflection::type_of: distinguishes a type identifier from its full name")
{
    constexpr auto& t = type_of<position>;
    static_assert(t.name() == "position");
    CHECK_EQ(t.full_name(), std::meta::display_string_of(^^position));
    CHECK(t.full_name().ends_with("::position"));
}

TEST_CASE("reflection::type_of: short names preserve qualified template arguments")
{
    constexpr auto& t = type_of<wrapper<position>>;
    CHECK_EQ(t.name(), "wrapper<" + std::string{type_of<position>.full_name()} + ">");
    CHECK_EQ(t.full_name(), std::meta::display_string_of(^^wrapper<position>));
}

TEST_CASE("reflection::type_of: a pointer keeps its display spelling")
{
    constexpr auto& t = type_of<position*>;
    CHECK_EQ(t.name(), t.full_name());
    CHECK_EQ(t.full_name(), std::meta::display_string_of(^^position*));
}

TEST_CASE("reflection::for_each_field: visits the original fields in declaration order")
{
    vec2 v{2, 3};
    int count = 0;
    for_each_field(v, [&](std::string_view name, auto& value) {
        static_assert(std::same_as<decltype(value), const float&>);
        CHECK_EQ(name, count == 0 ? "x" : "y");
        CHECK_EQ(&value, count == 0 ? &v.x : &v.y);
        ++count;
    });
    CHECK_EQ(count, 2);
}

TEST_CASE("reflection::type_of: describes nested fields without an instance")
{
    struct owner
    {
        owner() = delete;
        position pos;
    };
    constexpr auto& t = type_of<owner>;
    static_assert(t.fields().front().type().fields().front().name() == "vec");
    CHECK_EQ(t.size(), sizeof(owner));
    CHECK_EQ(t.alignment(), alignof(owner));
    REQUIRE_EQ(t.fields().size(), 1);
    CHECK_EQ(t.fields()[0].name(), "pos");
    CHECK_EQ(&t.fields()[0].type(), &type_of<position>);
    const auto fields = type_of<vec2>.fields();
    REQUIRE_EQ(fields.size(), 2);
    CHECK_EQ(fields[0].name(), "x");
    CHECK_EQ(fields[1].name(), "y");
    CHECK_EQ(&fields[0].type(), &fields[1].type());
    CHECK_EQ(fields[0].type().name(), "float");
    CHECK(fields[0].type().fields().empty());
}

TEST_CASE("reflection::type::fields: lists only named public addressable value members")
{
    struct mixed
    {
        mixed() = delete;
        unsigned bits : 3;
        volatile int status;
        int& alias;
        const int visible;

    private:
        int hidden;
    };
    const auto fields = type_of<mixed>.fields();
    REQUIRE_EQ(fields.size(), 1);
    CHECK_EQ(fields.front().name(), "visible");
    CHECK_EQ(&fields.front().type(), &type_of<int>);
}

TEST_CASE("reflection::const_value_ref::try_as: preserves identity and const access through nested reads")
{
    static_assert(!std::constructible_from<const_value_ref, position&&>);
    position pos{{1, 2}};
    const_value_ref root{pos};
    const auto vec = root.type().fields().front().read(root);
    const auto y = vec.type().fields()[1].read(vec);
    static_assert(std::same_as<decltype(y.try_as<float>()), const float*>);
    CHECK_EQ(y.try_as<float>(), &pos.vec.y);
    CHECK_EQ(y.try_as<int>(), nullptr);
}

TEST_CASE("reflection::field::read: rejects a value of the wrong parent type")
{
    vec2 v{};
    CHECK_THROWS_AS((void)type_of<position>.fields().front().read(const_value_ref{v}), std::bad_cast);
}

}} // namespace ant::reflection
