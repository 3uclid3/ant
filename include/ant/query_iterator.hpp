#pragma once

#include <cstddef>
#include <iterator>

#include <ant/detail/query/query_cursor.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/query_fwd.hpp>

namespace ant {

template<typename Signature>
class query_iterator
{
public:
    using row_type = query_row<Signature>;
    using value_type = row_type;
    using difference_type = std::ptrdiff_t;
    using reference = row_type;
    using pointer = void;
    using iterator_category = std::input_iterator_tag;
    using iterator_concept = std::input_iterator_tag;

public:
    query_iterator() noexcept = delete;
    query_iterator(const query_iterator&) noexcept = default;
    query_iterator& operator=(const query_iterator&) noexcept = default;
    query_iterator(query_iterator&&) noexcept = default;
    query_iterator& operator=(query_iterator&&) noexcept = default;

    query_iterator(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept;

    auto operator==(const query_iterator& other) const noexcept -> bool;
    auto operator!=(const query_iterator& other) const noexcept -> bool = default;

    auto operator++() noexcept -> query_iterator&;
    auto operator++(int) noexcept -> query_iterator;

    auto operator*() const noexcept -> row_type;

private:
    detail::query_cursor _cursor;
    detail::query_layout_view<Signature> _layout;
};

template<typename Signature>
query_iterator<Signature>::query_iterator(detail::query_cursor cursor, detail::query_layout_view<Signature> layout) noexcept
    : _cursor(std::move(cursor))
    , _layout(std::move(layout))
{
}

template<typename Signature>
auto query_iterator<Signature>::operator==(const query_iterator& other) const noexcept -> bool
{
    return _cursor == other._cursor;
}

template<typename Signature>
auto query_iterator<Signature>::operator++() noexcept -> query_iterator&
{
    _cursor.advance();

    return *this;
}

template<typename Signature>
auto query_iterator<Signature>::operator++(int) noexcept -> query_iterator
{
    query_iterator temp = *this;
    ++(*this);
    return temp;
}

template<typename Signature>
auto query_iterator<Signature>::operator*() const noexcept -> row_type
{
    return row_type(_cursor, _layout);
}

} // namespace ant
