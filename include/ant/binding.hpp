#pragma once

#include <functional>
#include <utility>

#include <ant/batch.hpp>
#include <ant/changeset.hpp>
#include <ant/component.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/detail/store/store.hpp>
#include <ant/detail/system/system_arguments.hpp>
#include <ant/detail/type_traits/system_traits.hpp>
#include <ant/env.hpp>
#include <ant/query.hpp>
#include <ant/relation/relation_bitset.hpp>
#include <ant/signature/query_join_signature_traits.hpp>
#include <ant/type_list.hpp>

namespace ant {
namespace detail {
class lifecycle_registry;
} // namespace detail

struct binding_descriptor
{
    struct changeset_descriptor
    {
        template<typename Signature>
        static constexpr auto describe() -> changeset_descriptor;

        auto is_valid() const noexcept -> bool;

        component_bitset attaches;
        component_bitset detaches;

        relation_bitset links;
        relation_bitset unlinks;

        component_bitset sets;
        component_bitset unsets;

        bool create{false};
        bool destroy{false};
    };

    struct env_descriptor
    {
        template<typename Signature>
        static constexpr auto describe() -> env_descriptor;

        auto is_valid() const noexcept -> bool;

        component_bitset reads;
        component_bitset writes;

        component_bitset requireds;
    };

    struct queries_descriptor
    {
        template<typename Signatures>
        static constexpr auto describe() -> queries_descriptor;

        template<typename... Signatures>
        static constexpr auto describe(type_list<Signatures...>) -> queries_descriptor;

        auto is_valid() const noexcept -> bool;

        component_bitset reads;
        component_bitset writes;
        component_bitset excludes;
    };

    template<typename F, typename... Supplied>
    static constexpr auto describe() -> binding_descriptor;

    auto is_valid() const noexcept -> bool;

    changeset_descriptor changeset;
    env_descriptor env;
    queries_descriptor queries;
};

template<typename... Supplied>
class basic_binding
{
private:
    friend class database;
    friend class detail::lifecycle_registry;

    template<typename F>
    basic_binding(detail::store& store, F&& func);

public:
    basic_binding(basic_binding&&) = default;
    basic_binding& operator=(basic_binding&&) = default;

    basic_binding(const basic_binding&) = delete;
    basic_binding& operator=(const basic_binding&) = delete;

    auto is_ready() const noexcept -> bool;
    auto invoke(batch& changes, Supplied... supplied) -> void;
    auto descriptor() const noexcept -> const binding_descriptor&;

private:
    using fn = std::move_only_function<void(detail::store& store, batch&, Supplied&&...)>;

    template<typename F>
    static auto make_fn(F&& func) -> fn;

    binding_descriptor _descriptor;
    fn _fn;
    detail::store* _store{nullptr};
};

using binding = basic_binding<>;

template<typename Signature>
constexpr auto binding_descriptor::changeset_descriptor::describe() -> binding_descriptor::changeset_descriptor
{
    using signature_traits = changeset_signature_traits<Signature>;

    binding_descriptor::changeset_descriptor descriptor;

    descriptor.attaches = component_bitset_of<typename signature_traits::attach>();
    descriptor.detaches = component_bitset_of<typename signature_traits::detach>();

    descriptor.links = relation_bitset_of<typename signature_traits::link>();
    descriptor.unlinks = relation_bitset_of<typename signature_traits::unlink>();

    descriptor.sets = component_bitset_of<typename signature_traits::set_env>();
    descriptor.unsets = component_bitset_of<typename signature_traits::unset_env>();

    descriptor.create = signature_traits::can_create;
    descriptor.destroy = signature_traits::can_destroy;

    return descriptor;
}

template<typename Signature>
constexpr auto binding_descriptor::env_descriptor::describe() -> binding_descriptor::env_descriptor
{
    using signature_traits = env_signature_traits<Signature>;

    binding_descriptor::env_descriptor descriptor;

    descriptor.reads = component_bitset_of<typename signature_traits::read>();
    descriptor.writes = component_bitset_of<typename signature_traits::write>();

    descriptor.requireds = component_bitset_of<type_list_transform_t<std::remove_const, typename signature_traits::required>>();

    return descriptor;
}

template<typename Signatures>
constexpr auto binding_descriptor::queries_descriptor::describe() -> binding_descriptor::queries_descriptor
{
    return describe(Signatures());
}

template<typename... Signature>
constexpr auto binding_descriptor::queries_descriptor::describe(type_list<Signature...>) -> binding_descriptor::queries_descriptor
{
    binding_descriptor::queries_descriptor descriptor;
    const auto add_part = [&descriptor](auto traits) {
        using signature_traits = decltype(traits);
        using included = type_list_concat_t<typename signature_traits::required, typename signature_traits::optional>;

        using read_types = type_list_transform_t<std::remove_const, type_list_filter_t<detail::is_read, included>>;
        using write_types = type_list_filter_t<detail::is_write, included>;
        using excluded_types = typename signature_traits::excluded;

        descriptor.reads |= component_bitset_of<read_types>();
        descriptor.writes |= component_bitset_of<write_types>();
        descriptor.excludes |= component_bitset_of<excluded_types>();
    };

    (add_part(query_signature_traits<Signature>{}), ...);

    using joins = type_list_fold_concat_t<typename query_signature_traits<Signature>::flatten_joined...>;
    if constexpr (type_list_size_v<joins> != 0)
    {
        descriptor.reads |= component_bitset_of<type_list_transform_t<detail::query_join_member, joins>>();
        [&add_part]<typename... Join>(type_list<Join...>) {
            (add_part(query_join_signature_traits<Join>{}), ...);
        }(joins{});
    }

    return descriptor;
}

inline auto binding_descriptor::changeset_descriptor::is_valid() const noexcept -> bool
{
    return create || destroy || attaches.any() || detaches.any() || links.any() || unlinks.any() || sets.any() || unsets.any();
}

inline auto binding_descriptor::env_descriptor::is_valid() const noexcept -> bool
{
    return reads.any() || writes.any();
}

inline auto binding_descriptor::queries_descriptor::is_valid() const noexcept -> bool
{
    return reads.any() || writes.any();
}

template<typename F, typename... Supplied>
constexpr auto binding_descriptor::describe() -> binding_descriptor
{
    using traits = detail::system_traits<F, Supplied...>;

    binding_descriptor descriptor;

    if constexpr (traits::has_changeset)
    {
        using signature = detail::system_parameter_signature_t<typename traits::changeset>;

        descriptor.changeset = changeset_descriptor::describe<signature>();
    }

    if constexpr (traits::has_env)
    {
        using signature = detail::system_parameter_signature_t<typename traits::env>;

        descriptor.env = env_descriptor::describe<signature>();
    }

    if constexpr (traits::has_queries)
    {
        using signatures = detail::system_parameter_signature_t<typename traits::queries>;

        descriptor.queries = queries_descriptor::describe<signatures>();
    }

    return descriptor;
}

inline auto binding_descriptor::is_valid() const noexcept -> bool
{
    return changeset.is_valid() || env.is_valid() || queries.is_valid();
}

template<typename... Supplied>
template<typename F>
basic_binding<Supplied...>::basic_binding(detail::store& store, F&& func)
    : _descriptor(binding_descriptor::describe<F, Supplied...>())
    , _fn(make_fn(std::forward<F>(func)))
    , _store(&store)
{
}

template<typename... Supplied>
auto basic_binding<Supplied...>::is_ready() const noexcept -> bool
{
    return _descriptor.env.requireds.none() || _store->envs.contains(_descriptor.env.requireds);
}

template<typename... Supplied>
auto basic_binding<Supplied...>::invoke(batch& changes, Supplied... supplied) -> void
{
    ANT_ASSERT(&changes.schema() == &_store->schema, "batch belongs to another database");
    _fn(*_store, changes, std::forward<Supplied>(supplied)...);
}

template<typename... Supplied>
auto basic_binding<Supplied...>::descriptor() const noexcept -> const binding_descriptor&
{
    return _descriptor;
}

template<typename... Supplied>
template<typename F>
auto basic_binding<Supplied...>::make_fn(F&& func) -> fn
{
    return [func = std::forward<F>(func), args = detail::system_arguments_for<F, Supplied...>{}](detail::store& store, batch& changes, Supplied&&... supplied) mutable {
        args.invoke(store, changes._accumulator, func, std::forward<Supplied>(supplied)...);
    };
}

} // namespace ant
