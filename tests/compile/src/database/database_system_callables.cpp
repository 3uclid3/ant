#include <ant/database.hpp>

namespace ant { namespace {

struct position
{
    float x;
};

[[maybe_unused]] auto named_lambda(database& db) -> void
{
    auto system = [](query_of<position>) {};
    auto bound = db.bind(system);
    db.execute(system);
}

auto update(query_of<position>) -> void
{
}

struct updater
{
    auto operator()(query_of<position>) const noexcept -> void;
};

auto updater::operator()(query_of<position>) const noexcept -> void
{
}

[[maybe_unused]] auto other_callables(database& db, batch& changes) -> void
{
    const updater object;
    db.execute(object);
    db.bind(object).invoke(changes);
    db.execute(updater{});
    db.bind(updater{}).invoke(changes);

    db.execute(update);
    db.bind(update).invoke(changes);
    auto pointer = &update;
    db.execute(pointer);
    db.bind(pointer).invoke(changes);

    const auto spawn = [](changeset_of<create> cs) { return cs.create(); };
    db.execute(spawn, changes);
    db.bind(spawn).invoke(changes);
}

}} // namespace ant
