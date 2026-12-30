#pragma once

#include <meta>
#include <utility>

#include <ant/reflection/detail/members.hpp>

namespace ant::reflection {

template<typename T, typename Visitor>
constexpr auto for_each_field(const T& object, Visitor&& visitor) -> void;

template<typename T, typename Visitor>
constexpr auto for_each_field(const T& object, Visitor&& visitor) -> void
{
    template for (constexpr auto member : std::define_static_array(detail::members<T>()))
    {
        visitor(std::meta::identifier_of(member), std::as_const(object.[:member:]));
    }
}

} // namespace ant::reflection
