#pragma once

#include <utility>

#include <ant/component/component_meta.hpp>
#include <ant/detail/component/component_construct.hpp>
#include <ant/detail/core/assert.hpp>
#include <ant/detail/core/containers.hpp>

namespace ant::detail {

class table_column
{
public:
    explicit table_column(const component_meta& meta) noexcept;
    ~table_column();

    table_column(const table_column& other) = delete;
    auto operator=(const table_column& other) -> table_column& = delete;

    table_column(table_column&& other);
    auto operator=(table_column&& other) -> table_column&;

    auto emplace_back() -> std::size_t;
    auto emplace_back(component_construct ctor) -> std::size_t;
    auto replace(std::size_t index, component_construct ctor) -> void;
    auto splice_back(table_column& source, std::size_t source_index) -> std::size_t;
    auto swap_and_pop(std::size_t index) noexcept -> void;

    template<typename T>
    auto at(std::size_t index) const noexcept -> const T&;

    template<typename T>
    auto at(std::size_t index) noexcept -> T&;

    auto empty() const noexcept -> bool;
    auto size() const noexcept -> std::size_t;

    auto meta() const noexcept -> const component_meta&;

private:
    auto ensure_capacity(std::size_t capacity) -> void;
    auto construct(void* dst, component_construct& ctor) -> void;
    auto relocate(void* dst, void* src) noexcept -> void;

    auto at_raw(std::size_t index) const noexcept -> const void*;
    auto at_raw(std::size_t index) noexcept -> void*;

    vector<std::byte*> _blocks; // block = meta.stride_per_block * meta.stride
    std::size_t _size{0};

    const component_meta* _meta{nullptr};
};

template<typename T>
auto table_column::at(std::size_t index) const noexcept -> const T&
{
    ANT_ASSERT(_meta->index == component_indexer::get<T>(), "Mismatched component type");
    return *static_cast<const T*>(at_raw(index));
}

template<typename T>
auto table_column::at(std::size_t index) noexcept -> T&
{
    return const_cast<T&>(std::as_const(*this).template at<T>(index));
}

} // namespace ant::detail
