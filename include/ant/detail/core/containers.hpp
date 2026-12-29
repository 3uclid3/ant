#pragma once

#include <array>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <ant/detail/core/allocator.hpp>

namespace ant::detail {

template<typename T, std::size_t Size>
using array = std::array<T, Size>;

template<typename T>
using deque = std::deque<T, ant::detail::allocator<T>>;

template<typename T>
using vector = std::vector<T, ant::detail::allocator<T>>;

template<typename K, typename V, typename Hash = std::hash<K>, typename Pred = std::equal_to<K>>
using unordered_map = std::unordered_map<K, V, Hash, Pred, ant::detail::allocator<std::pair<const K, V>>>;

template<typename K, typename Hash = std::hash<K>, typename Pred = std::equal_to<K>>
using unordered_set = std::unordered_set<K, Hash, Pred, ant::detail::allocator<K>>;

} // namespace ant::detail
