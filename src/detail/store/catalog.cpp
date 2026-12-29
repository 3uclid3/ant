#include <ant/detail/store/catalog.hpp>

#include <bit>
#include <utility>

namespace ant::detail {
namespace {

// Table identity depends only on set bits, even after detaching the highest component.
auto canonicalize(component_bitset& components) -> void;

auto canonicalize(component_bitset& components) -> void
{
    auto blocks = components.blocks_view();
    while (!blocks.empty() && blocks.back() == 0)
    {
        blocks = blocks.first(blocks.size() - 1);
    }

    components.resize(blocks.empty() ? 0 : (blocks.size() - 1) * component_bitset::bits_per_block + std::bit_width(blocks.back()));
}

} // namespace

catalog::catalog(const schema& schema)
    : _schema(&schema)
{
    _component_tables.resize(schema.component_range());
}

auto catalog::empty() const noexcept -> bool
{
    return size() == 0;
}

auto catalog::size() const noexcept -> std::size_t
{
    return _tables.size();
}

auto catalog::index_of(component_bitset components) const noexcept -> std::size_t
{
    canonicalize(components);
    const auto it = _table_signatures.find(components);
    return it != _table_signatures.end() ? it->second : npos;
}

auto catalog::ensure_of(component_bitset components) -> std::size_t
{
    canonicalize(components);
    if (components.empty())
    {
        return npos;
    }

    auto [it, inserted] = _table_signatures.try_emplace(std::move(components), npos);

    if (inserted)
    {
        it->second = emplace_table(it->first);

        it->first.for_each_set([this, table = it->second](std::size_t c) {
            _component_tables[c].push(table);
        });
    }

    return it->second;
}

auto catalog::at(std::size_t idx) const noexcept -> const table&
{
    ANT_ASSERT(idx < size(), "table index out of range");
    return _tables[idx];
}

auto catalog::at(std::size_t idx) noexcept -> table&
{
    return const_cast<table&>(std::as_const(*this).at(idx));
}

auto catalog::find_seed_component(const component_bitset& required) const noexcept -> std::size_t
{
    std::size_t best = npos;
    std::size_t best_count = std::numeric_limits<std::size_t>::max();

    required.for_each_set([&](std::size_t index) {
        const std::size_t count = index < _component_tables.size() ? _component_tables[index].count() : 0;

        if (count < best_count)
        {
            best = index;
            best_count = count;
        }
    });

    return best_count == 0 ? npos : best;
}

// use the seed component's list of tables and filter down to matches
auto catalog::find_matches(const component_bitset& required, std::size_t seed_index, table_bitset& table_matches) const noexcept -> void
{
    table_matches = _component_tables[seed_index];
    required.for_each_set([this, &table_matches](std::size_t index) {
        table_matches &= _component_tables[index];
    });
}

auto catalog::emplace_table(const component_bitset& components) -> std::size_t
{
    const std::size_t index = _tables.size();
    _tables.emplace_back(components, *_schema);
    return index;
}

} // namespace ant::detail
