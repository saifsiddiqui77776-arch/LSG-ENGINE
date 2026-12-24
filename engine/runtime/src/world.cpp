#include "lsg/runtime/world.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lsg::runtime {

Actor::Actor(std::string name) : name_(std::move(name)) {}

void Actor::tick(float delta_seconds) {
    if (!active_ || !std::isfinite(delta_seconds) || delta_seconds < 0.0F) return;
    for (const auto& component : components_) {
        if (component->enabled()) component->tick(delta_seconds);
    }
}

bool PlayerController::possess(EntityId pawn) noexcept {
    if (!pawn.valid()) return false;
    pawn_ = pawn;
    return true;
}

PlayerController& GameMode::add_player_controller() {
    controllers_.emplace_back();
    return controllers_.back();
}

PlayerController* GameMode::controller(std::uint32_t index) noexcept {
    return index < controllers_.size() ? &controllers_[index] : nullptr;
}

Level::Level(std::string name) : name_(std::move(name)) {}

Actor* Level::find(EntityId id) noexcept {
    if (!id.valid() || id.index >= actors_.size()) return nullptr;
    Actor* actor = actors_[id.index].get();
    return actor && actor->id() == id ? actor : nullptr;
}

const Actor* Level::find(EntityId id) const noexcept {
    if (!id.valid() || id.index >= actors_.size()) return nullptr;
    const Actor* actor = actors_[id.index].get();
    return actor && actor->id() == id ? actor : nullptr;
}

bool Level::destroy(EntityId id) noexcept {
    Actor* actor = find(id);
    if (!actor) return false;
    actors_[id.index].reset();
    return true;
}

void Level::tick(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) return;
    for (const auto& actor : actors_) if (actor) actor->tick(delta_seconds);
}

Level& World::create_level(std::string name) {
    if (Level* existing = level(name)) return *existing;
    levels_.push_back(std::make_unique<Level>(std::move(name)));
    return *levels_.back();
}

Level* World::level(std::string_view name) noexcept {
    const auto found = std::find_if(levels_.begin(), levels_.end(), [&](const auto& item) {
        return item->name() == name;
    });
    return found == levels_.end() ? nullptr : found->get();
}

void World::tick(float delta_seconds) {
    if (!std::isfinite(delta_seconds) || delta_seconds < 0.0F) return;
    for (const auto& item : levels_) item->tick(delta_seconds);
}

} // namespace lsg::runtime
