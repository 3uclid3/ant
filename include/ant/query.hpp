#pragma once

#include <optional>

#include <ant/detail/core/containers.hpp>
#include <ant/detail/query/query_cursor.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/table.hpp>
#include <ant/entity.hpp>
#include <ant/query_fwd.hpp>
#include <ant/query_iterator.hpp>
#include <ant/signature/query_signature_traits.hpp>
#include <ant/type_list.hpp>

namespace ant {
namespace detail {
template<typename Signature>
class compiled_query;
} // namespace detail

template<typename Signature>
class query
{
public:
    using signature = Signature;
    using signature_traits = query_signature_traits<Signature>;

    using row_type = query_row<Signature>;
    using iterator = query_iterator<Signature>;

public:
    auto row(entity e) -> std::optional<row_type>;

    auto begin() -> iterator;
    auto end() -> iterator;

private:
    query(detail::query_layout_view<Signature> layout);

    auto make_cursor(std::size_t table_index, std::size_t row_index) noexcept -> detail::query_cursor;

    detail::query_layout_view<Signature> _layout;

    friend class detail::compiled_query<Signature>;
};

template<typename Signature>
class query_row final
{
public:
    using signature = query<Signature>::signature;
    using signature_traits = query<Signature>::signature_traits;

    using iterator = query<Signature>::iterator;

    operator bool() const noexcept;

    auto entity() const noexcept -> ant::entity;

    template<typename T>
    requires(signature_traits::template is_required<T> || signature_traits::template is_required<const T>)
    auto get() const noexcept -> const T&;

    template<typename T>
    requires(signature_traits::template is_required<T>)
    auto get() noexcept -> T&;

    template<typename T>
    requires(signature_traits::template is_optional<T> || signature_traits::template is_optional<const T>)
    auto get() const noexcept -> const T*;

    template<typename T>
    requires(signature_traits::template is_optional<T>)
    auto get() noexcept -> T*;

    template<typename T>
    requires(signature_traits::template is_optional<T> || signature_traits::template is_optional<const T>)
    auto has() const noexcept -> bool;

private:
    query_row(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept;

private:
    detail::query_cursor _cursor;
    detail::query_layout_view<Signature> _layout;

    friend class query<Signature>;
    friend class query_iterator<Signature>;
};

template<typename Signature>
auto count_rows(query<Signature> q) -> std::size_t
{
    std::size_t count = 0;
    auto end = q.end();
    for (auto it = q.begin(); it != end; ++it)
    {
        ++count;
    }
    return count;
}

template<typename Signature>
auto query<Signature>::row(entity e) -> std::optional<row_type>
{
    std::span tables = _layout.tables();
    for (std::size_t table_index = 0; table_index < tables.size(); ++table_index)
    {
        const detail::table* table = tables[table_index];
        const std::size_t row_index = table->row_of(e);

        if (row_index != detail::table::npos)
        {
            return query_row<Signature>(make_cursor(table_index, row_index), _layout);
        }
    }

    return std::nullopt;
}

template<typename Signature>
auto query<Signature>::begin() -> iterator
{
    std::size_t table_index = 0;

    std::span tables = _layout.tables();
    while (table_index < tables.size() && tables[table_index]->empty())
    {
        ++table_index;
    }

    return iterator(make_cursor(table_index, 0), _layout);
}

template<typename Signature>
auto query<Signature>::end() -> iterator
{
    return iterator(make_cursor(_layout.tables().size(), 0), _layout);
}

template<typename Signature>
query<Signature>::query(detail::query_layout_view<Signature> layout)
    : _layout(layout)
{
}

template<typename Signature>
auto query<Signature>::make_cursor(std::size_t table_index, std::size_t row_index) noexcept -> detail::query_cursor
{
    return detail::query_cursor{_layout.tables(), table_index, row_index};
}

template<typename Signature>
query_row<Signature>::operator bool() const noexcept
{
    return _cursor.is_valid();
}

template<typename Signature>
auto query_row<Signature>::entity() const noexcept -> ant::entity
{
    return _cursor.entity();
}

template<typename Signature>
template<typename T>
requires(query_row<Signature>::signature_traits::template is_required<T> || query_row<Signature>::signature_traits::template is_required<const T>)
auto query_row<Signature>::get() const noexcept -> const T&
{
    const std::size_t column_index = _layout.template column<T>(_cursor.table_index());

    return _cursor.table().template at<T>(_cursor.row_index(), column_index);
}

template<typename Signature>
template<typename T>
requires(query_row<Signature>::signature_traits::template is_required<T>)
auto query_row<Signature>::get() noexcept -> T&
{
    const std::size_t column_index = _layout.template column<T>(_cursor.table_index());

    return _cursor.table().template at<T>(_cursor.row_index(), column_index);
}

template<typename Signature>
template<typename T>
requires(query_row<Signature>::signature_traits::template is_optional<T> || query_row<Signature>::signature_traits::template is_optional<const T>)
auto query_row<Signature>::get() const noexcept -> const T*
{
    const std::size_t column_index = _layout.template column<T>(_cursor.table_index());

    return column_index != detail::table::npos ? &_cursor.table().template at<T>(_cursor.row_index(), column_index) : nullptr;
}

template<typename Signature>
template<typename T>
requires(query_row<Signature>::signature_traits::template is_optional<T>)
auto query_row<Signature>::get() noexcept -> T*
{
    const std::size_t column_index = _layout.template column<T>(_cursor.table_index());

    return column_index != detail::table::npos ? &_cursor.table().template at<T>(_cursor.row_index(), column_index) : nullptr;
}

template<typename Signature>
template<typename T>
requires(query_row<Signature>::signature_traits::template is_optional<T> || query_row<Signature>::signature_traits::template is_optional<const T>)
auto query_row<Signature>::has() const noexcept -> bool
{
    const std::size_t column_index = _layout.template column<T>(_cursor.table_index());

    return column_index != detail::table::npos;
}

template<typename Signature>
query_row<Signature>::query_row(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept
    : _cursor(std::move(cursor))
    , _layout(layout)
{
}

} // namespace ant
