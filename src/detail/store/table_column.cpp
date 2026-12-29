#include <ant/detail/store/table_column.hpp>

#include <cstring>

#include <ant/detail/core/memory.hpp>

namespace ant::detail {

table_column::table_column(const component_meta& meta) noexcept
    : _meta(&meta)
{
}

table_column::table_column(table_column&& other)
    : _blocks(std::move(other._blocks))
    , _size(std::exchange(other._size, 0))
    , _meta(other._meta)
{
}

auto table_column::operator=(table_column&& other) -> table_column&
{
    if (this != &other)
    {
        if (_meta->vtable.destroy)
        {
            for (std::size_t i = 0; i < _size; ++i)
            {
                _meta->vtable.destroy(at_raw(i));
            }
        }
        for (std::byte* block : _blocks)
        {
            deallocate(block, _meta->stride * _meta->stride_per_block, _meta->alignment);
        }

        _blocks = std::move(other._blocks);
        _size = std::exchange(other._size, 0);
        _meta = other._meta;
    }
    return *this;
}

table_column::~table_column()
{
    if (_meta->vtable.destroy)
    {
        for (std::size_t i = 0; i < _size; ++i)
        {
            _meta->vtable.destroy(at_raw(i));
        }
    }

    for (std::byte* block : _blocks)
    {
        deallocate(block, _meta->stride * _meta->stride_per_block, _meta->alignment);
    }
}

auto table_column::emplace_back() -> std::size_t
{
    return emplace_back(component_construct{.meta = _meta});
}

auto table_column::emplace_back(component_construct ctor) -> std::size_t
{
    ANT_ASSERT(ctor.meta == _meta, "mismatched component_meta");

    ensure_capacity(_size + 1);

    const std::size_t index = _size++;
    construct(at_raw(index), ctor);
    return index;
}

auto table_column::replace(std::size_t index, component_construct ctor) -> void
{
    ANT_ASSERT(index < _size, "Out of bounds");
    ANT_ASSERT(ctor.meta == _meta, "mismatched component_meta");

    void* slot = at_raw(index);
    if (_meta->vtable.destroy)
    {
        _meta->vtable.destroy(slot);
    }
    construct(slot, ctor);
}

auto table_column::splice_back(table_column& source, std::size_t source_index) -> std::size_t
{
    ANT_ASSERT(_meta == source._meta, "Mismatched component_meta");

    ensure_capacity(_size + 1);

    // move from source
    const std::size_t index = _size++;
    relocate(at_raw(index), source.at_raw(source_index));

    // if source is not last, move last to source_index
    // source_index is already destroyed/moved-from
    const std::size_t last_source_index = --source._size;
    if (source_index != last_source_index)
    {
        source.relocate(source.at_raw(source_index), source.at_raw(last_source_index));
    }

    return index;
}

auto table_column::swap_and_pop(std::size_t index) noexcept -> void
{
    ANT_ASSERT(index < _size, "Out of bounds");

    const std::size_t last_index = _size - 1;

    if (_meta->vtable.destroy)
    {
        _meta->vtable.destroy(at_raw(index));
    }
    if (index != last_index)
    {
        relocate(at_raw(index), at_raw(last_index));
    }

    --_size;
}

auto table_column::empty() const noexcept -> bool
{
    return size() == 0;
}

auto table_column::size() const noexcept -> std::size_t
{
    return _size;
}

auto table_column::meta() const noexcept -> const component_meta&
{
    return *_meta;
}

auto table_column::ensure_capacity(std::size_t capacity) -> void
{
    const std::size_t current_capacity = _blocks.size() * _meta->stride_per_block;

    if (capacity > current_capacity)
    {
        _blocks.push_back(static_cast<std::byte*>(allocate(_meta->stride * _meta->stride_per_block, _meta->alignment)));
    }
}

auto table_column::construct(void* dst, component_construct& ctor) -> void
{
    if (ctor.fn)
    {
        ctor.fn(dst);
    }
    else if (_meta->vtable.default_construct)
    {
        _meta->vtable.default_construct(dst);
    }
}

auto table_column::relocate(void* dst, void* src) noexcept -> void
{
    if (_meta->vtable.relocate)
    {
        _meta->vtable.relocate(dst, src);
    }
    else
    {
        std::memcpy(dst, src, _meta->size);
    }
}

auto table_column::at_raw(std::size_t index) const noexcept -> const void*
{
    const std::size_t block_index = index / _meta->stride_per_block;
    const std::size_t block_offset = (index % _meta->stride_per_block) * _meta->stride;

    ANT_ASSERT(block_index < _blocks.size());

    return _blocks[block_index] + block_offset;
}

auto table_column::at_raw(std::size_t index) noexcept -> void*
{
    return const_cast<void*>(std::as_const(*this).at_raw(index));
}

} // namespace ant::detail
