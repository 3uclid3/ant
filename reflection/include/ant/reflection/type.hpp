#pragma once

#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>

#include <ant/reflection/const_value_ref.hpp>
#include <ant/reflection/detail/descriptor.hpp>
#include <ant/reflection/field.hpp>

namespace ant::reflection {

class type
{
public:
    constexpr type(std::string_view name, std::string_view full_name, std::size_t size, std::size_t alignment, std::span<const field> fields) noexcept;

    [[nodiscard]] constexpr auto name() const noexcept -> std::string_view;
    [[nodiscard]] constexpr auto full_name() const noexcept -> std::string_view;
    [[nodiscard]] constexpr auto size() const noexcept -> std::size_t;
    [[nodiscard]] constexpr auto alignment() const noexcept -> std::size_t;
    [[nodiscard]] constexpr auto fields() const noexcept -> std::span<const field>;

private:
    std::string_view _name;
    std::string_view _full_name;
    std::size_t _size;
    std::size_t _alignment;
    std::span<const field> _fields;
};

template<typename T>
inline constexpr const type& type_of = detail::descriptor<std::remove_cvref_t<T>>;

constexpr type::type(std::string_view name, std::string_view full_name, std::size_t size, std::size_t alignment, std::span<const field> fields) noexcept
    : _name(name), _full_name(full_name), _size(size), _alignment(alignment), _fields(fields)
{}

constexpr auto type::name() const noexcept -> std::string_view
{
    return _name;
}

constexpr auto type::full_name() const noexcept -> std::string_view
{
    return _full_name;
}

constexpr auto type::size() const noexcept -> std::size_t
{
    return _size;
}

constexpr auto type::alignment() const noexcept -> std::size_t
{
    return _alignment;
}

constexpr auto type::fields() const noexcept -> std::span<const field>
{
    return _fields;
}

} // namespace ant::reflection
