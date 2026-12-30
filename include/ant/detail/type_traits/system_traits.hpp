#pragma once

#include <algorithm>
#include <type_traits>

#include <ant/changeset_fwd.hpp>
#include <ant/detail/type_traits/function_traits.hpp>
#include <ant/env_fwd.hpp>
#include <ant/query_fwd.hpp>

namespace ant::detail {

template<typename Parameter>
struct is_query : std::false_type
{};

template<typename Signature>
struct is_query<query<Signature>> : std::true_type
{};

template<typename Parameter>
inline constexpr bool is_query_v = is_query<Parameter>::value;

template<typename Parameter>
struct is_env : std::false_type
{};

template<typename Signature>
struct is_env<env<Signature>> : std::true_type
{};

template<typename Parameter>
inline constexpr bool is_env_v = is_env<Parameter>::value;

template<typename Parameter>
struct is_changeset : std::false_type
{};

template<typename Signature>
struct is_changeset<changeset<Signature>> : std::true_type
{};

template<typename Parameter>
inline constexpr bool is_changeset_v = is_changeset<Parameter>::value;

template<typename Parameter>
struct is_system_parameter : std::bool_constant<is_changeset_v<Parameter> || is_env_v<Parameter> || is_query_v<Parameter>>
{};

template<typename Parameter>
inline constexpr bool is_system_parameter_v = is_system_parameter<Parameter>::value;

template<typename F, typename... Supplied>
struct system_traits
{
    using functor = std::remove_cvref_t<F>;
    using returns = function_traits<functor>::return_type;
    using parameters = function_traits<functor>::argument_types;

    using supplied_parameters = type_list<Supplied...>;
    // Let the assertion below diagnose a missing supplied parameter before type_list_drop does.
    using injected_parameters = type_list_drop_t<std::min(sizeof...(Supplied), type_list_size_v<parameters>), parameters>;

    using queries = type_list_filter_t<is_query, injected_parameters>;
    using changeset = type_list_filter_one_t<is_changeset, injected_parameters>;
    using env = type_list_filter_one_t<is_env, injected_parameters>;

    static constexpr bool has_changeset = !std::is_same_v<changeset, std::nullptr_t>;
    static constexpr bool has_env = !std::is_same_v<env, std::nullptr_t>;
    static constexpr bool has_queries = type_list_size_v<queries> > 0;

    static_assert(type_list_size_v<parameters> > 0, "No system parameters found");
    static_assert(sizeof...(Supplied) <= type_list_size_v<parameters>, "System is missing supplied parameters");
    static_assert(std::is_same_v<injected_parameters, type_list_filter_t<is_system_parameter, injected_parameters>>, "Invalid system parameters, expected changeset<...>, env<...> or query<...>");
    static_assert(type_list_size_v<type_list_filter_t<is_changeset, injected_parameters>> <= 1, "Multiple changeset<> parameters found");
    static_assert(type_list_size_v<type_list_filter_t<is_env, injected_parameters>> <= 1, "Multiple env<> parameters found");
};

template<typename T>
struct system_parameter_signature;

template<typename Signature>
struct system_parameter_signature<changeset<Signature>>
{
    using type = Signature;
};

template<typename Signature>
struct system_parameter_signature<env<Signature>>
{
    using type = Signature;
};

template<typename... Signature>
struct system_parameter_signature<type_list<query<Signature>...>>
{
    using type = type_list<Signature...>;
};

template<typename T>
using system_parameter_signature_t = typename system_parameter_signature<T>::type;

} // namespace ant::detail
