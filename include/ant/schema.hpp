#pragma once

#include <optional>

#include <ant/component/component_bitset.hpp>
#include <ant/component/component_index.hpp>
#include <ant/component/component_meta.hpp>
#include <ant/detail/component/component_meta.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/rel_member.hpp>
#include <ant/detail/relation/relation_meta.hpp>
#include <ant/rel.hpp>
#include <ant/rel_traits.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation/relation_meta.hpp>

namespace ant {

struct component_options
{
    std::optional<std::size_t> stride_per_block;
};

struct relation_options
{
};

class schema
{
public:
    class builder
    {
    public:
        builder() noexcept = default;

        builder(builder&&) noexcept = default;
        builder(const builder&) = delete;

        auto operator=(builder&&) noexcept -> builder& = default;
        auto operator=(const builder&) -> builder& = delete;

        template<typename T>
        requires(detail::component_type<T> || detail::is_rel_v<T>)
        auto define() -> builder&;

        template<detail::component_type T>
        auto define_component(const component_options& options) -> builder&;

        template<typename T>
        requires(detail::is_rel_v<T>)
        auto define_relation(const relation_options& options) -> builder&;

        auto build() -> schema;

    private:
        auto define_impl(const component_options& options, component_meta&& meta) -> void;
        auto define_impl(const relation_options& options, relation_meta&& meta) -> void;

        detail::vector<component_meta> _components;
        detail::vector<relation_meta> _relations;
    };

public:
    schema(const schema&) = delete;
    schema& operator=(const schema&) = delete;

    schema(schema&&) noexcept = default;
    schema& operator=(schema&&) noexcept = default;

    template<typename T>
    [[nodiscard]] auto is_defined() const noexcept -> bool;

    template<typename T>
    [[nodiscard]] auto meta_of() const noexcept -> std::conditional_t<detail::is_rel_v<T>, const relation_meta&, const component_meta&>;

    [[nodiscard]] auto is_component_defined(component_index index) const noexcept -> bool;
    [[nodiscard]] auto is_relation_defined(relation_index index) const noexcept -> bool;

    [[nodiscard]] auto component_meta_of(component_index index) const noexcept -> const component_meta&;
    [[nodiscard]] auto relation_meta_of(relation_index index) const noexcept -> const relation_meta&;

    [[nodiscard]] auto rel_member_component_bitset() const noexcept -> const component_bitset&;
    [[nodiscard]] auto rel_member_relation(component_index member) const noexcept -> const relation_meta&;

    [[nodiscard]] auto component_empty() const noexcept -> bool;
    [[nodiscard]] auto component_count() const noexcept -> component_index;
    [[nodiscard]] auto component_range() const noexcept -> component_index; // max component_index + 1

    [[nodiscard]] auto relation_empty() const noexcept -> bool;
    [[nodiscard]] auto relation_count() const noexcept -> relation_index;
    [[nodiscard]] auto relation_range() const noexcept -> relation_index; // max relation_index + 1

private:
    schema() noexcept = default;

    component_bitset _components;
    detail::vector<component_meta> _component_dense;
    detail::vector<component_meta*> _component_sparse;

    component_bitset _rel_member_components;
    detail::unordered_map<component_index, relation_index> _rel_member_relations;

    detail::vector<relation_meta> _relation_dense;
    detail::vector<relation_meta*> _relation_sparse;
};

template<typename T>
requires(detail::component_type<T> || detail::is_rel_v<T>)
auto schema::builder::define() -> builder&
{
    if constexpr (detail::is_rel_v<T>)
    {
        static constexpr relation_options default_options{};
        return define_relation<T>(default_options);
    }
    else
    {
        static constexpr component_options default_options{};
        return define_component<T>(default_options);
    }
}

template<detail::component_type T>
auto schema::builder::define_component(const component_options& options) -> builder&
{
    define_impl(options, detail::make_component_meta<T>());
    return *this;
}

template<typename T>
requires(detail::is_rel_v<T>)
auto schema::builder::define_relation(const relation_options& options) -> builder&
{
    using first_member = detail::rel_member<T, typename rel_traits<T>::first::role>;
    using second_member = detail::rel_member<T, typename rel_traits<T>::second::role>;

    define_impl(component_options{}, detail::make_component_meta<first_member>());
    define_impl(component_options{}, detail::make_component_meta<second_member>());
    define_impl(options, detail::make_relation_meta<T>());

    return *this;
}

template<typename T>
auto schema::is_defined() const noexcept -> bool
{
    if constexpr (detail::is_rel_v<T>)
    {
        return is_relation_defined(relation_index_of<T>());
    }
    else
    {
        return is_component_defined(component_index_of<T>());
    }
}

template<typename T>
auto schema::meta_of() const noexcept -> std::conditional_t<detail::is_rel_v<T>, const relation_meta&, const component_meta&>
{
    if constexpr (detail::is_rel_v<T>)
    {
        return relation_meta_of(relation_index_of<T>());
    }
    else
    {
        return component_meta_of(component_index_of<T>());
    }
}

} // namespace ant
