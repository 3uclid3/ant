#include <ant.testing/scene_text.hpp>
#include <doctest/doctest.h>

#include <string_view>

namespace ant::testing { namespace {

using namespace std::string_view_literals;

TEST_CASE("scene_text: literal storage excludes the terminating null")
{
    constexpr scene_text text{"hello"};
    static_assert(text.data.size() == 5);
    CHECK_EQ(text.data.back(), 'o');
}

TEST_CASE("scene_text: empty text is an identity for concatenation")
{
    constexpr scene_text empty{""};
    constexpr scene_text text{"hello"};
    static_assert(empty.data.empty());
    CHECK_EQ(std::string_view(empty + empty), ""sv);
    CHECK_EQ(std::string_view(empty + text), "hello"sv);
    CHECK_EQ(std::string_view(text + empty), "hello"sv);
}

TEST_CASE("scene_text: concatenation preserves both operands in order")
{
    constexpr auto text = scene_text{"hello"} + scene_text{" world"};
    CHECK_EQ(std::string_view(text), "hello world"sv);
}

TEST_CASE("scene_text: concatenation preserves embedded nulls")
{
    constexpr auto text = scene_text{"a\0b"} + scene_text{"c"};
    CHECK_EQ(std::string_view(text), "a\0bc"sv);
}

}} // namespace ant::testing
