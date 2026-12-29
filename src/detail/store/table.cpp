#include <ant/detail/store/table.hpp>

#include <algorithm>
#include <memory_resource>

#include <ant/detail/core/assert.hpp>
#include <ant/schema.hpp>

namespace ant::detail {

table::table(component_bitset components, const schema& schema)
    : _components(std::move(components))
{
    _columns.reserve(_components.count());
    _sparse_columns.resize(schema.component_range(), npos);

    _components.for_each_set([&](std::size_t index) {
        _sparse_columns[index] = _columns.size();
        _columns.emplace_back(schema.component_meta_of(index));
    });
}

auto table::contains(entity e) const noexcept -> bool
{
    return entity_traits::to_index(e) != npos && row_of(e) != npos;
}

auto table::insert(entity e) -> std::size_t
{
    std::array<std::byte, sizeof(component_construct) * 256> buffer;
    std::pmr::monotonic_buffer_resource mbr{buffer.data(), buffer.size(), pmr::get_default_resource()};
    std::pmr::vector<component_construct> ctors(&mbr);
    ctors.reserve(_columns.size());

    for (std::size_t i = 0; i < _columns.size(); ++i)
    {
        ctors.emplace_back(component_construct{nullptr, &_columns[i].meta()});
    }

    return insert(e, ctors);
}

auto table::insert(entity e, std::span<component_construct> ctors) -> std::size_t
{
    ANT_ASSERT(ctors.size() == _columns.size(), "ctors count mismatch");

    const auto index = entity_traits::to_index(e);
    ANT_ASSERT(index != npos, "invalid entity");

    ensure_sparse_capacity(index + 1);

    ANT_ASSERT(_sparse_rows[index] == npos, "insertion does not support existing rows yet");

    _sparse_rows[index] = _rows.size();
    _rows.push_back(e);

    for (std::size_t c = 0; c < _columns.size(); ++c)
    {
        _columns[c].emplace_back(std::move(ctors[c]));
    }

    ANT_ASSERT(std::ranges::all_of(_columns, [this](const table_column& c) { return c.size() == _rows.size(); }), "column size mismatch after adding row");

    return _sparse_rows[index];
}

auto table::replace(std::size_t row, std::span<component_construct> ctors) -> void
{
    for (auto& ctor : ctors)
    {
        const auto column = column_of(ctor.meta->index);
        ANT_ASSERT(column != npos, "replacement component not found");
        _columns[column].replace(row, std::move(ctor));
    }
}

auto table::splice_swap_back(entity e, table& source, std::span<component_construct> ctors) -> spliced
{
    ANT_ASSERT(source.contains(e), "entity not found in source");

    const auto index = entity_traits::to_index(e);

    ANT_ASSERT(index != npos, "invalid entity");

    ensure_sparse_capacity(index + 1);

    ANT_ASSERT(_sparse_rows[index] == npos, "insertion from source does not support existing rows yet");

    _sparse_rows[index] = _rows.size();
    _rows.push_back(e);

    const auto source_row = source._sparse_rows[index];
    for (auto& column : _columns)
    {
        const auto src_col_idx = source.column_of(column.meta().index);
        if (!ctors.empty() && ctors.front().meta->index == column.meta().index)
        {
            column.emplace_back(std::move(ctors.front()));
            ctors = ctors.subspan(1);
            if (src_col_idx != npos)
            {
                source._columns[src_col_idx].swap_and_pop(source_row);
            }
        }
        else if (src_col_idx != npos)
        {
            column.splice_back(source._columns[src_col_idx], source_row);
        }
        else
        {
            column.emplace_back();
        }
    }
    ANT_ASSERT(ctors.empty(), "unmatched component constructors");

    for (table_column& src_column : source._columns)
    {
        if (!_components.test(src_column.meta().index))
        {
            src_column.swap_and_pop(source_row);
        }
    }

    constexpr bool erase_columns = false;
    const entity swapped = source.erase_swap_back_impl(e, erase_columns);

    ANT_ASSERT(std::ranges::all_of(_columns, [this](const table_column& c) { return c.size() == _rows.size(); }), "column size mismatch after splicing row");

    return spliced{.row = _sparse_rows[index], .swapped = swapped};
}

auto table::erase_swap_back(entity e) -> entity
{
    return erase_swap_back_impl(e, true);
}

auto table::column_of(component_index index) const noexcept -> std::size_t
{
    return index < _sparse_columns.size() ? _sparse_columns[index] : npos;
}

auto table::row_of(entity e) const noexcept -> std::size_t
{
    const auto index = entity_traits::to_index(e);
    ANT_ASSERT(index != npos, "Invalid entity index");
    const auto row = index < _sparse_rows.size() ? _sparse_rows[index] : npos;
    return row != npos && _rows[row] == e ? row : npos;
}

auto table::entity_at(std::size_t row_index) const noexcept -> entity
{
    return _rows[row_index];
}

auto table::erase_swap_back_impl(entity e, bool erase_columns) -> entity
{
    const auto index = entity_traits::to_index(e);

    ANT_ASSERT(index != npos, "Invalid entity index");

    if (index >= _sparse_rows.size() || _sparse_rows[index] == npos)
    {
        return entity_traits::invalid();
    }

    const auto row_index = _sparse_rows[index];

    if (erase_columns)
    {
        for (auto& column : _columns)
        {
            column.swap_and_pop(row_index);
        }
    }

    ANT_ASSERT(!_rows.empty(), "rows cannot be empty when an entity is registered");

    entity replacement = entity_traits::invalid();

    if (const auto last_row_index = _rows.size() - 1; row_index != last_row_index)
    {
        replacement = _rows.back();

        _rows[row_index] = replacement;
        _sparse_rows[entity_traits::to_index(_rows[last_row_index])] = row_index;
    }

    _sparse_rows[index] = npos;
    _rows.pop_back();

    return replacement;
}

auto table::ensure_sparse_capacity(std::size_t capacity) -> void
{
    if (capacity > _sparse_rows.size())
    {
        _sparse_rows.resize(capacity, npos);
    }
}

} // namespace ant::detail
