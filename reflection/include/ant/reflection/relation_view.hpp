#pragma once

#include <span>
#include <string_view>

#include <ant/entity.hpp>
#include <ant/relation/relation_end.hpp>
#include <ant/relation/relation_index.hpp>

namespace ant::reflection {

struct relation_view
{
    relation_index index;
    std::string_view name;
    std::string_view full_name;
    relation_end role;
    std::span<const entity> related;
};

} // namespace ant::reflection
