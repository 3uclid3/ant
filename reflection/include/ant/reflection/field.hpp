#pragma once

#include <string_view>

namespace ant::reflection {

class type;
class const_value_ref;

class field
{
public:
    using read_fn = const_value_ref (*)(const_value_ref);

    constexpr field(std::string_view name, const reflection::type& type, read_fn read) noexcept;

    [[nodiscard]] constexpr auto name() const noexcept -> std::string_view;
    [[nodiscard]] constexpr auto type() const noexcept -> const reflection::type&;
    [[nodiscard]] constexpr auto read(const_value_ref parent) const -> const_value_ref;

private:
    std::string_view _name;
    const reflection::type* _type;
    read_fn _read;
};

constexpr field::field(std::string_view name, const reflection::type& type, read_fn read) noexcept
    : _name(name), _type(&type), _read(read)
{}

constexpr auto field::name() const noexcept -> std::string_view
{
    return _name;
}

constexpr auto field::type() const noexcept -> const reflection::type&
{
    return *_type;
}

} // namespace ant::reflection
