#pragma once

#include <format>
#include <source_location>
#include <string>
#include <string_view>

#include <doctest/doctest.h>

#include <ant/assert.hpp>

namespace ant::testing {

inline auto install_default_assert_handler() -> void;

inline auto install_default_assert_handler() -> void
{
    ant::set_assert_handler([](std::string_view condition_str, std::string_view message, std::source_location location) {
        std::string fail_message;
        if (message.empty())
        {
            fail_message = std::format("ANT_ASSERT failed: {}\n  at {}:{}", condition_str, location.file_name(), location.line());
        }
        else
        {
            fail_message = std::format("ANT_ASSERT failed: {}\n  message: {}\n  at {}:{}", condition_str, message, location.file_name(), location.line());
        }
        DOCTEST_FAIL(fail_message);
    });
}

} // namespace ant::testing
