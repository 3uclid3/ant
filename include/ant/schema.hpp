#pragma once

#include <optional>

#include <ant/component/component_bitset.hpp>
#include <ant/component/component_index.hpp>
#include <ant/component/component_meta.hpp>
#include <ant/concepts.hpp>
#include <ant/detail/component/component_meta.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/relation/relation_member.hpp>
#include <ant/detail/relation/relation_meta.hpp>
#include <ant/rel.hpp>
#include <ant/relation/relation_index.hpp>
#include <ant/relation/relation_meta.hpp>
#include <ant/relation_traits.hpp>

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
        auto define() -> builder&;

        template<component T>
        auto define_component(const component_options& options) -> builder&;

        template<relation T>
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
    [[nodiscard]] auto meta_of() const noexcept -> std::conditional_t<relation<T>, const relation_meta&, const component_meta&>;

    [[nodiscard]] auto is_component_defined(component_index index) const noexcept -> bool;
    [[nodiscard]] auto is_relation_defined(relation_index index) const noexcept -> bool;

    [[nodiscard]] auto component_meta_of(component_index index) const noexcept -> const component_meta&;
    [[nodiscard]] auto relation_meta_of(relation_index index) const noexcept -> const relation_meta&;

    [[nodiscard]] auto relation_member_component_bitset() const noexcept -> const component_bitset&;
    [[nodiscard]] auto relation_from_member(component_index member) const noexcept -> const relation_meta&;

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

    component_bitset _relation_member_components;
    detail::unordered_map<component_index, relation_index> _relations_by_member;

    detail::vector<relation_meta> _relation_dense;
    detail::vector<relation_meta*> _relation_sparse;
};

template<typename T>
auto schema::builder::define() -> builder&
{
    if constexpr (relation<T>)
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

template<component T>
auto schema::builder::define_component(const component_options& options) -> builder&
{
    define_impl(options, detail::make_component_meta<T>());
    return *this;
}

template<relation T>
auto schema::builder::define_relation(const relation_options& options) -> builder&
{
    define<detail::relation_member<T, typename relation_traits<T>::first::role>>();
    define<detail::relation_member<T, typename relation_traits<T>::second::role>>();

    define_impl(options, detail::make_relation_meta<T>());

    return *this;
}

template<typename T>
auto schema::is_defined() const noexcept -> bool
{
    if constexpr (relation<T>)
    {
        return is_relation_defined(relation_indexer::get<T>());
    }
    else
    {
        return is_component_defined(component_indexer::get<T>());
    }
}

template<typename T>
auto schema::meta_of() const noexcept -> std::conditional_t<relation<T>, const relation_meta&, const component_meta&>
{
    if constexpr (relation<T>)
    {
        return relation_meta_of(relation_indexer::get<T>());
    }
    else
    {
        return component_meta_of(component_indexer::get<T>());
    }
}

} // namespace ant
