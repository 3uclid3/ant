#pragma once

#ifndef ANT_RELATION_BITSET_INPLACE_CAPACITY
#    define ANT_RELATION_BITSET_INPLACE_CAPACITY 64
#endif

#include <ant/detail/core/dynamic_bitset.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/type_list.hpp>

namespace ant {

using relation_bitset = detail::dynamic_bitset<ANT_RELATION_BITSET_INPLACE_CAPACITY>;

template<typename... T>
constexpr auto relation_bitset_of(type_list<T...>) -> relation_bitset;

template<typename TypeList>
requires(is_type_list_v<TypeList>)
constexpr auto relation_bitset_of() -> relation_bitset;

template<typename... T>
requires(... && !is_type_list_v<T>)
constexpr auto relation_bitset_of() -> relation_bitset;

template<typename... T>
constexpr auto relation_bitset_of(type_list<T...>) -> relation_bitset
{
    relation_index max = 0;
    ([&max, i = relation_indexer::get<T>()] { max = std::max(max, i); }(), ...);

    relation_bitset bitset;
    bitset.resize(max + 1);
    (bitset.set(relation_indexer::get<T>()), ...);
    return bitset;
}

template<typename TypeList>
requires(is_type_list_v<TypeList>)
constexpr auto relation_bitset_of() -> relation_bitset
{
    return relation_bitset_of(TypeList{});
}

template<typename... T>
requires(... && !is_type_list_v<T>)
constexpr auto relation_bitset_of() -> relation_bitset
{
    return relation_bitset_of(type_list<T...>{});
}

} // namespace ant
