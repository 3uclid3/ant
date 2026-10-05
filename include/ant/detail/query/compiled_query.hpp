#pragma once

#include <ant/component/component_bitset.hpp>
#include <ant/detail/core/containers.hpp>
#include <ant/detail/query/query_layout.hpp>
#include <ant/detail/store/catalog.hpp>
#include <ant/query.hpp>
#include <ant/schema.hpp>
#include <ant/type_list.hpp>

namespace ant { namespace detail {

template<typename Signature>
class compiled_query
{
public:
    using signature = Signature;
    using signature_traits = query_signature_traits<Signature>;

    using row_type = query_row<Signature>;
    using iterator = query_iterator<Signature>;

public:
    compiled_query() noexcept = default;
    compiled_query(const compiled_query&) = delete;
    compiled_query& operator=(const compiled_query&) = delete;
    compiled_query(compiled_query&&) = default;
    compiled_query& operator=(compiled_query&&) = default;

    compiled_query(catalog& cat);
    auto compile(catalog& cat) -> bool;

    auto query() const noexcept -> query<signature>;
    auto epoch() const noexcept -> std::size_t;

private:
    compiled_query(query_layout<signature>&& layout, std::size_t epoch);

    query_layout<signature> _layout;
    std::size_t _epoch{0};
};

auto epoch(const catalog& catalog) -> std::size_t;

template<typename Signature>
compiled_query<Signature>::compiled_query(catalog& cat)
{
    compile(cat);
}

template<typename Signature>
auto compiled_query<Signature>::compile(catalog& cat) -> bool
{
    auto epoch = ant::detail::epoch(cat);
    if (_epoch == epoch)
    {
        return false;
    }

    _layout.build(cat);
    _epoch = epoch;
    return true;
}

template<typename Signature>
auto compiled_query<Signature>::query() const noexcept -> ant::query<Signature>
{
    return ant::query<Signature>(_layout.view());
}

template<typename Signature>
auto compiled_query<Signature>::epoch() const noexcept -> std::size_t
{
    return _epoch;
}

}} // namespace ant::detail
