#include <algorithm>

#include <ant.testing/database_scene_backend.hpp>

namespace ant::testing {

database_scene_backend::database_scene_backend(database& db)
    : _db(db), _changes(db.make_batch())
{
}

auto database_scene_backend::begin(std::size_t count) -> void
{
    _entities.resize(count);
    _db.execute(
        [&](changeset_of<create> cs) {
            for (entity& e : _entities)
            {
                e = cs.create();
            }
        },
        _changes);
}

auto database_scene_backend::build(std::span<entity> handles) -> void
{
    _db.flush(std::span{&_changes, 1});
    std::ranges::copy(_entities, handles.begin());
}

} // namespace ant::testing
