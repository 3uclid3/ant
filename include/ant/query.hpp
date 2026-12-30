#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <optional>
#include <span>
#include <utility>

#include <ant/detail/core/containers.hpp>
#include <ant/detail/query/matches_query.hpp>
#include <ant/detail/query/query_cursor.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/detail/store/table.hpp>
#include <ant/entity.hpp>
#include <ant/query_fwd.hpp>
#include <ant/signature/query_signature_traits.hpp>
#include <ant/type_list.hpp>

namespace ant {
namespace detail {
template<typename Signature>
class compiled_query;
} // namespace detail

template<typename Signature, typename Relation, typename Role>
using query_join_type_of = std::conditional_t<
    detail::is_cardinality_one_v<Relation, Role>,
    query_row<typename query_signature_traits<Signature>::template joined_signature_of<Relation, Role>>,
    query_rows<typename query_signature_traits<Signature>::template joined_signature_of<Relation, Role>>>;

template<typename Signature>
class query final
{
public:
    using signature = Signature;
    using signature_traits = query_signature_traits<Signature>;

    using row_type = query_row<Signature>;

    class iterator
    {
    public:
        using value_type = row_type;
        using difference_type = std::ptrdiff_t;
        using reference = row_type;
        using pointer = void;
        using iterator_category = std::input_iterator_tag;
        using iterator_concept = std::input_iterator_tag;

        iterator() noexcept = default;
        iterator(const iterator&) noexcept = default;
        iterator& operator=(const iterator&) noexcept = default;
        iterator(iterator&&) noexcept = default;
        iterator& operator=(iterator&&) noexcept = default;

        auto operator==(const iterator& other) const noexcept -> bool;
        auto operator!=(const iterator& other) const noexcept -> bool = default;

        auto operator++() noexcept -> iterator&;
        auto operator++(int) noexcept -> iterator;

        auto operator*() const noexcept -> row_type;

    private:
        iterator(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept;

        detail::query_cursor _cursor;
        std::optional<detail::query_layout_view<Signature>> _layout;

        friend class query<Signature>;
    };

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
class query_rows final
{
public:
    using signature = Signature;
    using signature_traits = query<Signature>::signature_traits;

    using row_type = query_row<Signature>;

    class iterator
    {
    public:
        using value_type = row_type;
        using difference_type = std::ptrdiff_t;
        using reference = row_type;
        using pointer = void;
        using iterator_category = std::input_iterator_tag;
        using iterator_concept = std::input_iterator_tag;

        iterator() noexcept = default;
        iterator(const iterator&) noexcept = default;
        iterator& operator=(const iterator&) noexcept = default;
        iterator(iterator&&) noexcept = default;
        iterator& operator=(iterator&&) noexcept = default;

        auto operator==(const iterator& other) const noexcept -> bool;
        auto operator!=(const iterator& other) const noexcept -> bool = default;

        auto operator++() noexcept -> iterator&;
        auto operator++(int) noexcept -> iterator;

        auto operator*() const noexcept -> row_type;

    private:
        iterator(std::span<const entity> related_entities, std::size_t related_index, detail::query_layout_view<Signature> layout) noexcept;

        auto seek_match() noexcept -> void;

        detail::query_cursor _cursor;
        std::optional<detail::query_layout_view<Signature>> _layout;
        std::span<const entity> _related_entities;
        std::size_t _related_index{0};

        friend class query_rows<Signature>;
    };

public:
    auto row(entity e) -> std::optional<row_type>;

    auto begin() -> iterator;
    auto end() -> iterator;

private:
    template<typename ParentSignature>
    query_rows(query_row<ParentSignature>, detail::query_layout_view<Signature> layout, std::span<const entity> related_entities);

private:
    detail::query_layout_view<Signature> _layout;
    std::span<const entity> _related_entities;

    template<typename ParentSignature>
    friend class query_row;
};

template<typename Signature>
class query_row final
{
public:
    using signature = Signature;
    using signature_traits = query<Signature>::signature_traits;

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

    template<typename Relation, typename Role>
    requires(signature_traits::template is_joined<Relation, Role>)
    auto join() noexcept -> query_join_type_of<signature, Relation, Role>;

private:
    query_row(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept;

private:
    detail::query_cursor _cursor;
    detail::query_layout_view<Signature> _layout;

    friend class query<Signature>;
    friend class query_rows<Signature>;

    template<typename OtherSignature>
    friend class query_row;
};

template<typename Signature>
auto query<Signature>::iterator::operator==(const iterator& other) const noexcept -> bool
{
    return _cursor == other._cursor;
}

template<typename Signature>
auto query<Signature>::iterator::operator++() noexcept -> iterator&
{
    while (_cursor.advance() && !detail::matches_query(_cursor, *_layout))
    {
    }
    return *this;
}

template<typename Signature>
auto query<Signature>::iterator::operator++(int) noexcept -> iterator
{
    iterator previous = *this;
    ++(*this);
    return previous;
}

template<typename Signature>
auto query<Signature>::iterator::operator*() const noexcept -> row_type
{
    return row_type(_cursor, *_layout);
}

template<typename Signature>
query<Signature>::iterator::iterator(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept
    : _cursor(std::move(cursor))
    , _layout(layout)
{
    if (_cursor.is_valid() && !detail::matches_query(_cursor, *_layout))
    {
        ++(*this);
    }
}

template<typename Signature>
auto query<Signature>::row(entity e) -> std::optional<row_type>
{
    auto cursor = detail::query_cursor{_layout.tables(), e};
    if (cursor.is_valid() && detail::matches_query(cursor, _layout))
    {
        return row_type(cursor, _layout);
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
auto query_rows<Signature>::iterator::operator==(const iterator& other) const noexcept -> bool
{
    return _related_entities.data() == other._related_entities.data()
           && _related_entities.size() == other._related_entities.size()
           && _related_index == other._related_index;
}

template<typename Signature>
auto query_rows<Signature>::iterator::operator++() noexcept -> iterator&
{
    ++_related_index;
    seek_match();
    return *this;
}

template<typename Signature>
auto query_rows<Signature>::iterator::operator++(int) noexcept -> iterator
{
    iterator previous = *this;
    ++(*this);
    return previous;
}

template<typename Signature>
auto query_rows<Signature>::iterator::operator*() const noexcept -> row_type
{
    return row_type(_cursor, *_layout);
}

template<typename Signature>
query_rows<Signature>::iterator::iterator(std::span<const entity> related_entities, std::size_t related_index, detail::query_layout_view<Signature> layout) noexcept
    : _layout(layout)
    , _related_entities(related_entities)
    , _related_index(related_index)
{
    seek_match();
}

template<typename Signature>
auto query_rows<Signature>::iterator::seek_match() noexcept -> void
{
    const auto tables = _layout->tables();
    for (; _related_index < _related_entities.size(); ++_related_index)
    {
        _cursor = detail::query_cursor{tables, _related_entities[_related_index]};
        if (_cursor.is_valid() && detail::matches_query(_cursor, *_layout))
        {
            return;
        }
    }
    _cursor = detail::query_cursor{tables, tables.size(), 0};
}

template<typename Signature>
auto query_rows<Signature>::row(entity e) -> std::optional<row_type>
{
    if (std::ranges::none_of(_related_entities, [e](entity related) { return related == e; }))
    {
        return std::nullopt;
    }

    auto cursor = detail::query_cursor{_layout.tables(), e};
    if (cursor.is_valid() && detail::matches_query(cursor, _layout))
    {
        return row_type(cursor, _layout);
    }

    return std::nullopt;
}

template<typename Signature>
auto query_rows<Signature>::begin() -> iterator
{
    return iterator(_related_entities, 0, _layout);
}

template<typename Signature>
auto query_rows<Signature>::end() -> iterator
{
    return iterator(_related_entities, _related_entities.size(), _layout);
}

template<typename Signature>
template<typename ParentSignature>
query_rows<Signature>::query_rows(query_row<ParentSignature>, detail::query_layout_view<Signature> layout, std::span<const entity> related_entities)
    : _layout(layout)
    , _related_entities(related_entities)
{
    ANT_ASSERT(!_related_entities.empty());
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
template<typename Relation, typename Role>
requires(query_row<Signature>::signature_traits::template is_joined<Relation, Role>)
auto query_row<Signature>::join() noexcept -> query_join_type_of<signature, Relation, Role>
{
    using sub_row_signature = signature_traits::template joined_signature_of<Relation, Role>;
    using member_type = detail::relation_member<Relation, typename relation_traits<Relation>::template opposite_end<Role>::role>;
    const auto& member = _cursor.table().template at<member_type>(_cursor.row_index(), _layout.template column<member_type>(_cursor.table_index()));
    const auto child_layout = _layout.template sublayout<Relation, Role>();

    if constexpr (relation_traits<Relation>::template end<Role>::cardinality == cardinality::one)
    {
        auto cursor = detail::query_cursor{child_layout.tables(), member.related};
        ANT_ASSERT(cursor.is_valid(), "A qualified single join must contain its related entity");
        return query_row<sub_row_signature>(cursor, child_layout);
    }
    else
    {
        return query_rows<sub_row_signature>(*this, child_layout, member.related);
    }
}

template<typename Signature>
query_row<Signature>::query_row(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept
    : _cursor(std::move(cursor))
    , _layout(layout)
{
}

} // namespace ant
