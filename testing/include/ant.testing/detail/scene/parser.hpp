#pragma once

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <string_view>
#include <system_error>

#include <ant.testing/detail/scene/description.hpp>
#include <ant.testing/scene_error.hpp>
#include <ant/rel.hpp>

namespace ant::testing::detail::scene::parser {

constexpr auto token(std::string_view& line) -> std::string_view;
constexpr auto number(std::string_view text) -> std::size_t;
constexpr auto identifier(std::string_view source, std::string_view name) -> word;
constexpr auto parse_endpoint(std::string_view source, std::string_view text) -> endpoint;
constexpr auto parse_relation(std::string_view source, std::string_view line, description& result) -> void;
constexpr auto register_component(std::size_t index, description& result) -> void;
constexpr auto parse_component(std::string_view line, description& result) -> void;
constexpr auto parse_entity(std::string_view line, description& result) -> void;
constexpr auto parse_link(std::string_view source, std::string_view line, description& result) -> void;
constexpr auto parse(std::string_view text) -> description;

constexpr auto token(std::string_view& line) -> std::string_view
{
    constexpr std::string_view spaces = " \t\r";
    line.remove_prefix(std::min(line.size(), line.find_first_not_of(spaces)));
    auto word = line.substr(0, line.find_first_of(spaces));
    line.remove_prefix(word.size());
    return word;
}

constexpr auto number(std::string_view text) -> std::size_t
{
    std::size_t result{};
    const auto end = text.data() + text.size();
    const auto [ptr, error] = std::from_chars(text.data(), end, result);
    if (error != std::errc{} || ptr != end)
    {
        throw scene_error("expected an unsigned decimal component index or value");
    }
    return result;
}

constexpr auto identifier(std::string_view source, std::string_view name) -> word
{
    constexpr std::string_view characters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_0123456789";
    if (name.empty() || (name.front() >= '0' && name.front() <= '9') || name.find_first_not_of(characters) != name.npos)
    {
        throw scene_error("expected a scene relation or role identifier");
    }
    return {static_cast<std::size_t>(name.data() - source.data()), name.size()};
}

constexpr auto parse_endpoint(std::string_view source, std::string_view text) -> endpoint
{
    if (text.starts_with("one:"))
    {
        return {identifier(source, text.substr(4)), cardinality::one};
    }
    if (text.starts_with("many:"))
    {
        return {identifier(source, text.substr(5)), cardinality::many};
    }
    throw scene_error("expected one:role or many:role");
}

constexpr auto parse_relation(std::string_view source, std::string_view line, description& result) -> void
{
    const auto name = identifier(source, token(line));
    for (const auto& existing : result.relations)
    {
        if (existing.name.view(source) == name.view(source))
        {
            throw scene_error("duplicate scene relation");
        }
    }
    const auto first = parse_endpoint(source, token(line));
    const auto second = parse_endpoint(source, token(line));
    if (first.role.view(source) == second.role.view(source) || !token(line).empty())
    {
        throw scene_error("expected exactly two distinct relation roles");
    }
    result.relations.push_back({name, first, second});
}

constexpr auto register_component(std::size_t index, description& result) -> void
{
    if (!std::ranges::contains(result.indices, index))
    {
        result.indices.push_back(index);
    }
}

constexpr auto parse_component(std::string_view line, description& result) -> void
{
    auto index = token(line);
    if (index.empty())
    {
        throw scene_error("expected at least one component index");
    }
    while (!index.empty())
    {
        register_component(number(index), result);
        index = token(line);
    }
}

constexpr auto parse_entity(std::string_view line, description& result) -> void
{
    const auto name = token(line);
    if (name.empty() || std::ranges::contains(result.names, name))
    {
        throw scene_error("missing or duplicate scene entity name");
    }
    const auto owner = result.names.size();
    result.names.push_back(name);
    const auto start = result.components.size();
    while (true)
    {
        const auto word = token(line);
        if (word.empty())
        {
            break;
        }
        const auto equals = word.find('=');
        const auto index = number(word.substr(0, equals));
        const auto value = equals == word.npos ? index : number(word.substr(equals + 1));
        for (auto i = start; i < result.components.size(); ++i)
        {
            if (result.components[i].index == index)
            {
                throw scene_error("duplicate scene component");
            }
        }
        register_component(index, result);
        result.components.push_back({owner, index, value});
    }
}

constexpr auto parse_link(std::string_view source, std::string_view line, description& result) -> void
{
    const auto entity_index = [&] {
        const auto it = std::ranges::find(result.names, token(line));
        if (it == result.names.end())
        {
            throw scene_error("declare scene entities before linking them");
        }
        return static_cast<std::size_t>(it - result.names.begin());
    };
    const auto relation = token(line);
    const auto first = entity_index();
    const auto second = entity_index();
    if (first == second || !token(line).empty())
    {
        throw scene_error("expected link <relation> <first> <second> with distinct endpoints");
    }
    result.links.push_back({identifier(source, relation), first, second});
}

constexpr auto parse(std::string_view text) -> description
{
    description result;
    const auto source = text;
    while (!text.empty())
    {
        auto line = text.substr(0, text.find('\n'));
        text.remove_prefix(std::min(text.size(), line.size() + 1));

        const auto command = token(line);
        if (command.empty())
        {
            continue;
        }

        if (command == "component")
        {
            parse_component(line, result);
        }
        else if (command == "relation")
        {
            parse_relation(source, line, result);
        }
        else if (command == "entity")
        {
            parse_entity(line, result);
        }
        else if (command == "link")
        {
            parse_link(source, line, result);
        }
        else
        {
            throw scene_error("expected component, relation, entity or link");
        }
    }
    return result;
}

} // namespace ant::testing::detail::scene::parser
