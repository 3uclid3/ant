#pragma once

#include <cstddef>
#include <string_view>
#include <vector>

#include <ant/rel.hpp>

namespace ant::testing::detail::scene {

// Source slices keep the parsed instructions structural for use as template arguments.
struct word
{
    std::size_t offset;
    std::size_t length;

    constexpr auto view(std::string_view source) const -> std::string_view;
};

constexpr auto word::view(std::string_view source) const -> std::string_view
{
    return source.substr(offset, length);
}

struct endpoint
{
    word role;
    cardinality count;
};

struct declaration
{
    word name;
    endpoint first;
    endpoint second;
};

struct attachment
{
    std::size_t owner;
    std::size_t index;
    std::size_t value;
};

struct link
{
    word name;
    std::size_t first;
    std::size_t second;
};

struct description
{
    std::vector<std::string_view> names;
    std::vector<declaration> relations;
    std::vector<std::size_t> indices;
    std::vector<attachment> components;
    std::vector<link> links;
};

} // namespace ant::testing::detail::scene
