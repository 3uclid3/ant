#pragma once

#include <string_view>

#include <doctest/doctest.h>

#include <ant.testing/doctest.hpp>
#include <ant/detail/core/assert.hpp>

namespace ant::testing {

struct restore_assert_handler
{
    ~restore_assert_handler();
};

inline restore_assert_handler::~restore_assert_handler()
{
    install_default_assert_handler();
}

template<typename F>
auto expect_assert(F&& action, std::string_view expected) -> void;

template<typename F>
auto expect_assert(F&& action, std::string_view expected) -> void
{
    struct assertion
    {};

    restore_assert_handler restore;

    set_assert_handler([expected](std::string_view condition, std::string_view message, auto) {
        CHECK((condition == expected || message == expected));
        throw assertion{};
    });
    CHECK_THROWS_AS(action(), assertion);
}

} // namespace ant::testing
