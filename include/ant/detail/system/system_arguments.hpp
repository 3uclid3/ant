#pragma once

#include <tuple>
#include <utility>

#include <ant/changeset.hpp>
#include <ant/detail/query/compiled_query.hpp>
#include <ant/detail/store/store.hpp>
#include <ant/detail/type_traits/system_traits.hpp>
#include <ant/env.hpp>
#include <ant/query.hpp>

namespace ant::detail {

template<typename Signature>
class system_arguments;

template<typename F, typename... Supplied>
using system_arguments_for = system_arguments<typename system_traits<F, Supplied...>::injected_parameters>;

template<typename... Parameters>
class system_arguments<type_list<Parameters...>>
{
public:
    template<typename F, typename... Supplied>
    requires(!(is_changeset_v<Parameters> || ...))
    auto invoke(store& store, F&& func, Supplied&&... supplied) -> decltype(auto);

    template<typename F, typename... Supplied>
    auto invoke(store& store, change_accumulator& accumulator, F&& func, Supplied&&... supplied) -> decltype(auto);

private:
    template<typename F, typename Prepare, typename... Supplied>
    auto invoke_impl(F&& func, Prepare prepare, Supplied&&... supplied) -> decltype(auto);

    template<typename T>
    struct argument;

    template<typename ArgumentSignature>
    struct argument<changeset<ArgumentSignature>>
    {
        auto get(detail::store& store, change_accumulator& accumulator) -> changeset<ArgumentSignature>;
    };

    template<typename ArgumentSignature>
    struct argument<env<ArgumentSignature>>
    {
        auto get(detail::store& store) -> env<ArgumentSignature>;
    };

    template<typename ArgumentSignature>
    struct argument<query<ArgumentSignature>>
    {
        auto get(detail::store& store) -> query<ArgumentSignature>;

        compiled_query<ArgumentSignature> compiled;
    };

private:
    [[no_unique_address]] std::tuple<argument<Parameters>...> _tuple;
};

template<typename... Parameters>
template<typename ArgumentSignature>
auto system_arguments<type_list<Parameters...>>::argument<changeset<ArgumentSignature>>::get(detail::store& store, change_accumulator& accumulator) -> changeset<ArgumentSignature>
{
    return changeset<ArgumentSignature>(accumulator, store.entities);
}

template<typename... Parameters>
template<typename ArgumentSignature>
auto system_arguments<type_list<Parameters...>>::argument<env<ArgumentSignature>>::get(detail::store& store) -> env<ArgumentSignature>
{
    return env<ArgumentSignature>(store.envs);
}

template<typename... Parameters>
template<typename ArgumentSignature>
auto system_arguments<type_list<Parameters...>>::argument<query<ArgumentSignature>>::get(detail::store& store) -> query<ArgumentSignature>
{
    compiled.compile(store.catalog);
    return compiled.query();
}

template<typename... Parameters>
template<typename F, typename... Supplied>
requires(!(is_changeset_v<Parameters> || ...))
auto system_arguments<type_list<Parameters...>>::invoke(store& store, F&& func, Supplied&&... supplied) -> decltype(auto)
{
    return invoke_impl(std::forward<F>(func), [&](auto& arg) { return arg.get(store); }, std::forward<Supplied>(supplied)...);
}

template<typename... Parameters>
template<typename F, typename... Supplied>
auto system_arguments<type_list<Parameters...>>::invoke(store& store, change_accumulator& accumulator, F&& func, Supplied&&... supplied) -> decltype(auto)
{
    auto prepare = [&]<typename T>(argument<T>& arg) {
        if constexpr (is_changeset_v<T>)
        {
            return arg.get(store, accumulator);
        }
        else
        {
            return arg.get(store);
        }
    };
    return invoke_impl(std::forward<F>(func), prepare, std::forward<Supplied>(supplied)...);
}

template<typename... Parameters>
template<typename F, typename Prepare, typename... Supplied>
auto system_arguments<type_list<Parameters...>>::invoke_impl(F&& func, Prepare prepare, Supplied&&... supplied) -> decltype(auto)
{
    auto call = [&](auto&... args) -> decltype(auto) {
        return std::forward<F>(func)(std::forward<Supplied>(supplied)..., prepare(args)...);
    };
    return std::apply(call, _tuple);
}

} // namespace ant::detail
