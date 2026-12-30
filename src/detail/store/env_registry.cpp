#include <ant/detail/store/env_registry.hpp>

#include <ant/detail/core/memory.hpp>

namespace ant::detail {

env_registry::env_registry(const schema& sch)
    : _schema(sch)
{
    _sparse.resize(sch.component_range(), component_indexer::npos);
    _components.resize(sch.component_range());
}

env_registry::~env_registry()
{
    for (auto& var : _dense)
    {
        if (var.meta->vtable.destroy)
        {
            var.meta->vtable.destroy(var.ptr);
        }

        deallocate(var.ptr, var.meta->size, var.meta->alignment);
    }
}

auto env_registry::contains(const component_bitset& required) const noexcept -> bool
{
    return (_components & required) == required;
}

auto env_registry::set(component_construct ctor) -> void
{
    const component_meta& meta = *ctor.meta;

    if (meta.vtable.destroy != nullptr && _sparse[meta.index] != component_indexer::npos)
    {
        meta.vtable.destroy(_dense[_sparse[meta.index]].ptr);
    }

    if (_sparse[meta.index] == component_indexer::npos)
    {
        _sparse[meta.index] = _dense.size();

        _dense.emplace_back(allocate(meta.stride, meta.alignment), &meta);

        _components.set(meta.index);
    }

    void* ptr = _dense[_sparse[meta.index]].ptr;

    if (ctor.fn)
    {
        ctor.fn(ptr);
    }
    else if (meta.vtable.default_construct)
    {
        meta.vtable.default_construct(ptr);
    }
}

auto env_registry::unset(const component_meta& meta) -> void
{
    ANT_ASSERT(_schema.get().is_component_defined(meta.index), "component undefined");

    const std::size_t dense_index = _sparse[meta.index];

    if (dense_index == component_indexer::npos)
    {
        return;
    }

    if (dense_index + 1 != _dense.size())
    {
        _sparse[_dense.back().meta->index] = std::exchange(_sparse[meta.index], component_indexer::npos);
        std::swap(_dense[dense_index], _dense.back());
    }
    else
    {
        _sparse[meta.index] = component_indexer::npos;
    }

    if (meta.vtable.destroy != nullptr)
    {
        meta.vtable.destroy(_dense.back().ptr);
    }

    _components.reset(meta.index);

    deallocate(_dense.back().ptr, meta.size, meta.alignment);

    _dense.pop_back();
}

auto env_registry::at_raw(size_type index) const noexcept -> const void*
{
    ANT_ASSERT(index < _sparse.size(), "index out of bounds");
    const size_type dense_index = _sparse[index];
    return dense_index != component_indexer::npos ? _dense[dense_index].ptr : nullptr;
}

auto env_registry::at_raw(size_type index) noexcept -> void*
{
    return const_cast<void*>(std::as_const(*this).at_raw(index));
}

} // namespace ant::detail
