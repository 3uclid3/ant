#pragma once

#include <span>

#include <ant/component/component_bitset.hpp>
#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/store/entity_traits.hpp>
#include <ant/detail/store/table_column.hpp>
#include <ant/entity.hpp>

namespace ant {

class schema;

namespace detail {

class table
{
public:
    struct spliced
    {
        std::size_t row;
        entity swapped;
    };

    static constexpr auto npos = entity_traits::index_npos;

    table() noexcept = default;
    table(component_bitset components, const schema& schema);

    table(const table&) = delete;
    table& operator=(const table&) = delete;

    table(table&&) = default;
    table& operator=(table&&) = default;

    auto contains(entity e) const noexcept -> bool;
    auto insert(entity e) -> std::size_t;
    auto insert(entity e, std::span<component_construct> ctors) -> std::size_t; // ctors are invalid after this call
    auto replace(std::size_t row, std::span<component_construct> ctors) -> void;
    // Constructors are sorted by component index. Omitted columns retain their source value or default construct.
    auto splice_swap_back(entity e, table& source, std::span<component_construct> ctors = {}) -> spliced;
    auto erase_swap_back(entity e) -> entity;

    template<typename T>
    auto column_of() const noexcept -> std::size_t;
    auto column_of(component_index index) const noexcept -> std::size_t;

    auto row_of(entity e) const noexcept -> std::size_t;
    auto entity_at(std::size_t row_index) const noexcept -> entity;

    template<typename T>
    auto at(std::size_t row_index) const noexcept -> const T&;

    template<typename T>
    auto at(std::size_t row_index) noexcept -> T&;

    template<typename T>
    auto at(std::size_t row_index, std::size_t column_index) const noexcept -> const T&;

    template<typename T>
    auto at(std::size_t row_index, std::size_t column_index) noexcept -> T&;

    auto empty() const noexcept -> bool;
    auto size() const noexcept -> std::size_t;

    auto components() const noexcept -> const component_bitset&;
    auto entities() const noexcept -> std::span<const entity>;

private:
    auto erase_swap_back_impl(entity e, bool erase_columns = true) -> entity;

    auto ensure_sparse_capacity(std::size_t capacity) -> void;

    component_bitset _components;
    vector<table_column> _columns;
    vector<std::size_t> _sparse_columns;
    vector<entity> _rows;
    vector<entity_traits::index_type> _sparse_rows;
};

template<typename T>
auto table::column_of() const noexcept -> std::size_t
{
    return column_of(component_indexer::get<T>());
}

template<typename T>
auto table::at(std::size_t row_index) const noexcept -> const T&
{
    return at<T>(row_index, column_of<T>());
}

template<typename T>
auto table::at(std::size_t row_index) noexcept -> T&
{
    return at<T>(row_index, column_of<T>());
}

template<typename T>
auto table::at(std::size_t row_index, std::size_t column_index) const noexcept -> const T&
{
    ANT_ASSERT(column_index < _columns.size());
    ANT_ASSERT(row_index < _rows.size());
    return _columns[column_index].at<T>(row_index);
}

template<typename T>
auto table::at(std::size_t row_index, std::size_t column_index) noexcept -> T&
{
    return const_cast<T&>(std::as_const(*this).at<T>(row_index, column_index));
}

inline auto table::empty() const noexcept -> bool
{
    return size() == 0;
}

inline auto table::size() const noexcept -> std::size_t
{
    return _rows.size();
}

inline auto table::components() const noexcept -> const component_bitset&
{
    return _components;
}

inline auto table::entities() const noexcept -> std::span<const entity>
{
    return _rows;
}

} // namespace detail
} // namespace ant
