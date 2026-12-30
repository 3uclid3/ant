#pragma once

#include <type_traits>

#include <ant/detail/type_traits/relation_traits_impl.hpp>

namespace ant {

template<typename T>
concept relation = detail::is_relation_v<std::remove_cvref_t<T>>;

template<typename T>
concept component = !relation<T>;

} // namespace ant
