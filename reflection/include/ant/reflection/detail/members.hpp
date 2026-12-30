#pragma once

#include <meta>
#include <type_traits>
#include <vector>

namespace ant::reflection::detail {

template<typename T>
consteval auto members() -> std::vector<std::meta::info>;

template<typename T>
consteval auto members() -> std::vector<std::meta::info>
{
    std::vector<std::meta::info> result;
    if constexpr (std::is_class_v<T>)
    {
        for (auto member : std::meta::nonstatic_data_members_of(^^T, std::meta::access_context::current()))
        {
            const auto member_type = std::meta::type_of(member);
            if (std::meta::is_public(member)
                && std::meta::has_identifier(member)
                && !std::meta::is_bit_field(member)
                && !std::meta::is_reference_type(member_type)
                && !std::meta::is_volatile_type(member_type))
            {
                result.push_back(member);
            }
        }
    }
    return result;
}

} // namespace ant::reflection::detail
