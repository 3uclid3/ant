#pragma once

#ifndef ANT_RELATION_NAME_ENABLED
#    ifdef NDEBUG
#        define ANT_RELATION_NAME_ENABLED 0
#    else
#        define ANT_RELATION_NAME_ENABLED 1
#    endif
#endif

#if ANT_RELATION_NAME_ENABLED

#    include <meta>
#    include <string_view>

namespace ant {

template<typename T>
[[nodiscard]] consteval auto relation_name_of() noexcept -> std::string_view;

template<typename T>
consteval auto relation_name_of() noexcept -> std::string_view
{
    return std::meta::display_string_of(^^T);
}

} // namespace ant

#endif
