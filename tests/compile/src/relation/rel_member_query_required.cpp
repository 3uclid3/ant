// expected-error: query_signature_traits: .*relationship.*component

#include <ant/database.hpp>

#include "parenthood.hpp"

namespace ant { namespace {

[[maybe_unused]] auto test(database& db) -> void;

auto test(database& db) -> void
{
    db.execute([](query_of<parent_member> rows) {
        for (auto row : rows)
        {
            row.get<parent_member>().related.clear();
        }
    });
}

}} // namespace ant
