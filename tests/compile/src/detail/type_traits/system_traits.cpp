#include <ant/detail/type_traits/system_traits.hpp>

#include <ant.testing/component.hpp>
#include <ant/changeset.hpp>
#include <ant/env.hpp>
#include <ant/query.hpp>

namespace ant::detail { namespace {

[[maybe_unused]] auto system(
    env_of<testing::component<0>*>,
    changeset_of<set_env<testing::component<0>>>,
    query_of<testing::component<0>*, testing::component<1>>,
    query_of<testing::component<0>, testing::component<1>*, exclude<testing::component<2>>>) -> void
{
}

[[maybe_unused]] auto system_env_only(env_of<testing::component<0>>) -> void
{
}

[[maybe_unused]] auto system_changeset_only(changeset_of<set_env<testing::component<0>>>) -> void
{
}

[[maybe_unused]] auto system_query_only(query_of<testing::component<0>>) -> void
{
}

struct system_callable_object
{
    auto operator()(env_of<testing::component<0>>) const -> void;
};

auto system_callable_object::operator()(env_of<testing::component<0>>) const -> void
{
}

[[maybe_unused]] auto system_lambda = [](changeset_of<set_env<testing::component<0>>>) -> void {
};

using traits = system_traits<decltype(system)>;
static_assert(std::is_same_v<traits::changeset, changeset_of<set_env<testing::component<0>>>>);
static_assert(std::is_same_v<traits::env, env_of<testing::component<0>*>>);
static_assert(type_list_size_v<traits::queries> == 2);
static_assert(std::is_same_v<type_list_at_t<0, traits::queries>, query_of<testing::component<0>*, testing::component<1>>>);
static_assert(std::is_same_v<type_list_at_t<1, traits::queries>, query_of<testing::component<0>, testing::component<1>*, exclude<testing::component<2>>>>);

using system_env_only_traits = system_traits<decltype(system_env_only)>;
static_assert(std::is_same_v<system_env_only_traits::changeset, std::nullptr_t>);
static_assert(std::is_same_v<system_env_only_traits::env, env_of<testing::component<0>>>);
static_assert(type_list_size_v<system_env_only_traits::queries> == 0);

using system_changeset_only_traits = system_traits<decltype(system_changeset_only)>;
static_assert(std::is_same_v<system_changeset_only_traits::changeset, changeset_of<set_env<testing::component<0>>>>);
static_assert(std::is_same_v<system_changeset_only_traits::env, std::nullptr_t>);
static_assert(type_list_size_v<system_changeset_only_traits::queries> == 0);

using system_query_only_traits = system_traits<decltype(system_query_only)>;
static_assert(std::is_same_v<system_query_only_traits::changeset, std::nullptr_t>);
static_assert(std::is_same_v<system_query_only_traits::env, std::nullptr_t>);
static_assert(type_list_size_v<system_query_only_traits::queries> == 1);
static_assert(std::is_same_v<type_list_at_t<0, system_query_only_traits::queries>, query_of<testing::component<0>>>);

using system_callable_object_traits = system_traits<system_callable_object>;
static_assert(std::is_same_v<system_callable_object_traits::changeset, std::nullptr_t>);
static_assert(std::is_same_v<system_callable_object_traits::env, env_of<testing::component<0>>>);
static_assert(type_list_size_v<system_callable_object_traits::queries> == 0);

using system_lambda_traits = system_traits<const decltype(system_lambda)&>;
static_assert(std::is_same_v<system_lambda_traits::changeset, changeset_of<set_env<testing::component<0>>>>);
static_assert(std::is_same_v<system_lambda_traits::env, std::nullptr_t>);
static_assert(type_list_size_v<system_lambda_traits::queries> == 0);

using callback = void(entity, const testing::component<0>&, query_of<testing::component<0>>, env_of<testing::component<1>>);
using callback_traits = system_traits<callback&, entity, const testing::component<0>&>;
static_assert(std::is_same_v<callback_traits::injected_parameters, type_list<query_of<testing::component<0>>, env_of<testing::component<1>>>>);
static_assert(callback_traits::has_env && callback_traits::has_queries && !callback_traits::has_changeset);

}} // namespace ant::detail
