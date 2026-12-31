#pragma once

#include <meta>
#include <string_view>

namespace ant::reflection::detail {

consteval auto type_name(std::meta::info type) -> std::string_view;

consteval auto type_name(std::meta::info type) -> std::string_view
{
    if (std::meta::has_identifier(type))
    {
        return std::meta::identifier_of(type);
    }

    const auto full_name = std::meta::display_string_of(type);
    if (std::meta::has_template_arguments(type))
    {
        // Strip only the enclosing scope, preserving qualified template arguments.
        const auto scope = std::meta::display_string_of(std::meta::parent_of(type));
        if (full_name.starts_with(scope) && full_name.substr(scope.size()).starts_with("::"))
        {
            return full_name.substr(scope.size() + 2);
        }
    }
    return full_name;
}

} // namespace ant::reflection::detail
