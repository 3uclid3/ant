#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>

namespace ant::testing {

template<std::size_t N>
struct scene_text
{
    constexpr scene_text() = default;
    consteval scene_text(const char (&text)[N + 1]);

    constexpr operator std::string_view() const noexcept;

    std::array<char, N> data{};
};

template<std::size_t N>
scene_text(const char (&)[N]) -> scene_text<N - 1>;

template<std::size_t LhsSize, std::size_t RhsSize>
consteval auto operator+(scene_text<LhsSize> lhs, scene_text<RhsSize> rhs);

template<std::size_t N>
consteval scene_text<N>::scene_text(const char (&text)[N + 1])
{
    std::copy_n(text, N, data.begin());
}

template<std::size_t N>
constexpr scene_text<N>::operator std::string_view() const noexcept
{
    return {data.data(), N};
}

template<std::size_t LhsSize, std::size_t RhsSize>
consteval auto operator+(scene_text<LhsSize> lhs, scene_text<RhsSize> rhs)
{
    scene_text<LhsSize + RhsSize> result;
    const auto next = std::ranges::copy(lhs.data, result.data.begin()).out;
    std::ranges::copy(rhs.data, next);
    return result;
}

} // namespace ant::testing
