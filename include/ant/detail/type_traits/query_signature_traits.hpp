#pragma once

#include <type_traits>

#include <ant/detail/type_traits/signature_traits.hpp>
#include <ant/relation_traits.hpp>
#include <ant/signature/query_signature.hpp>
#include <ant/type_list.hpp>

namespace ant::detail {

// Explode exclude<Types...> into type_list<exclude<Types>...>
template<typename T>
struct query_signature_explode
{
    using type = type_list<T>;
};

template<typename... Types>
struct query_signature_explode<exclude<Types...>>
{
    using type = type_list<exclude<Types>...>;
};

template<typename T>
using query_signature_explode_t = typename query_signature_explode<T>::type;

template<typename T>
struct is_join : std::false_type
{};

template<typename Relation, typename Role, typename... Parameters>
struct is_join<join<Relation, Role, Parameters...>> : std::true_type
{};

// Flatten joins in depth-first order, preserving each complete join type.
template<typename T>
struct flatten_join
{
    using type = type_list<>;
};

template<typename Relation, typename Role, typename... Parameters>
struct flatten_join<join<Relation, Role, Parameters...>>
{
    using type = type_list_fold_concat_t<type_list<join<Relation, Role, Parameters...>>, typename flatten_join<Parameters>::type...>;
};

template<typename Joins>
struct flatten_joined;

template<typename... Joins>
struct flatten_joined<type_list<Joins...>>
{
    using type = type_list_fold_concat_t<typename flatten_join<Joins>::type...>;
};

template<typename Joins>
using flatten_joined_t = typename flatten_joined<Joins>::type;

template<typename T>
struct is_excluded : std::false_type
{};

template<typename... Types>
struct is_excluded<exclude<Types...>> : std::true_type
{};

template<typename T>
struct is_required<exclude<T>> : std::false_type
{};

template<typename Relation, typename Role, typename... Parameters>
struct is_required<join<Relation, Role, Parameters...>> : std::false_type
{};

template<typename T>
struct is_optional<exclude<T>> : std::false_type
{};

template<typename Relation, typename Role, typename... Parameters>
struct is_optional<join<Relation, Role, Parameters...>> : std::false_type
{};

template<typename T>
struct remove_exclude
{
    using type = T;
};

template<typename T>
struct remove_exclude<exclude<T>>
{
    using type = std::remove_const_t<T>;
};

template<typename Lhs, typename Rhs>
using concat_remove_const_t = type_list_transform_t<std::remove_const, type_list_concat_t<Lhs, Rhs>>;

template<typename Lhs, typename Rhs>
static constexpr bool has_unique_component_types_v =
    type_list_size_v<concat_remove_const_t<Lhs, Rhs>> == type_list_size_v<type_list_unique_t<concat_remove_const_t<Lhs, Rhs>>>;

template<typename Joined>
struct remove_joined_parameters;

template<typename Relation, typename Role, typename... Parameters>
struct remove_joined_parameters<join<Relation, Role, Parameters...>>
{
    using type = type_list<Relation, Role>;
};

template<typename Joins>
static constexpr bool has_unique_joined_relations_v =
    type_list_size_v<Joins> == type_list_size_v<type_list_unique_t<type_list_transform_t<remove_joined_parameters, Joins>>>;

// Match the key while preserving the complete join, including its parameters.
template<typename Join, typename Relation, typename Role>
struct is_join_relation : std::false_type
{};

template<typename Relation, typename Role, typename... Parameters>
struct is_join_relation<join<Relation, Role, Parameters...>, Relation, Role> : std::true_type
{};

template<typename Relation, typename Role>
struct join_relation_predicate
{
    template<typename Join>
    using type = is_join_relation<Join, Relation, Role>;
};

template<typename Joins, typename Relation, typename Role>
using join_of = type_list_filter_one_t<join_relation_predicate<Relation, Role>::template type, Joins>;

// Match direct joins only; preceding siblings contribute their entire subtree.
template<typename Joins, typename Relation, typename Role, std::size_t Offset = 0>
struct join_index_of;

template<typename Relation, typename Role, std::size_t Offset>
struct join_index_of<type_list<>, Relation, Role, Offset> : std::integral_constant<std::size_t, type_list_npos_v>
{};

template<typename Head, typename... Tail, typename Relation, typename Role, std::size_t Offset>
struct join_index_of<type_list<Head, Tail...>, Relation, Role, Offset>
    : std::conditional_t<is_join_relation<Head, Relation, Role>::value,
                         std::integral_constant<std::size_t, Offset>,
                         join_index_of<type_list<Tail...>, Relation, Role, Offset + type_list_size_v<typename flatten_join<Head>::type>>>
{};

template<typename Joins, typename Relation, typename Role>
inline constexpr std::size_t join_index_of_v = join_index_of<Joins, Relation, Role>::value;

template<typename Join>
struct join_signature;

template<typename Relation, typename Role, typename... Parameters>
struct join_signature<join<Relation, Role, Parameters...>>
{
    using type = query_signature<Parameters...>;
};

template<>
struct join_signature<std::nullptr_t>
{
    using type = std::nullptr_t;
};

template<typename Joins, typename Relation, typename Role>
using join_signature_of = typename join_signature<join_of<Joins, Relation, Role>>::type;

template<typename Relation, typename Role>
static constexpr bool is_cardinality_one_v = relation_traits<Relation>::template end<Role>::cardinality == cardinality::one;

} // namespace ant::detail
