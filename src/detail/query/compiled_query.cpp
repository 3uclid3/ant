#include <ant/detail/query/compiled_query.hpp>

namespace ant::detail {

auto epoch(const catalog& catalog) -> std::size_t
{
    return catalog.size();
}

} // namespace ant::detail
