#pragma once

#include "lsg/core/math.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace lsg::runtime {

struct EntityId final {
    std::uint32_t index = 0;
    std::uint32_t generation = 0;
    [[nodiscard]] constexpr bool valid() const noexcept { return generation != 0; }
    [[nodiscard]] constexpr bool operator==(const EntityId&) const noexcept = default;
};

struct Transform final {
    lsg::core::Vec3 position{};
    lsg::core::Vec3 rotation{};
    lsg::core::Vec3 scale{1.0F, 1.0F, 1.0F};
};

class Actor;

class Component {
public:
    virtual ~Component() = default;
    Component(const Component&) = delete;
    Component& operator=(const Component&) = delete;
    [[nodiscard]] Actor& owner() const noexcept { return *owner_; }
    [[nodiscard]] bool enabled() const noexcept { return enabled_; }
    void set_enabled(bool value) noexcept { enabled_ = value; }
    virtual void tick(float delta_seconds) = 0;
protected:
    explicit Component(Actor& owner) noexcept : owner_(&owner) {}
private:
    Actor* owner_;
    bool enabled_ = true;
};

class Actor {
public:
    explicit Actor(std::string name = "Actor");
    virtual ~Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;
    [[nodiscard]] EntityId id() const noexcept { return id_; }
    [[nodiscard]] std::string_view name() const noexcept { return name_; }
    [[nodiscard]] Transform& transform() noexcept { return transform_; }
    [[nodiscard]] const Transform& transform() const noexcept { return transform_; }
    [[nodiscard]] bool active() const noexcept { return active_; }
    void set_active(bool active) noexcept { active_ = active; }

    template <typename T, typename... Args>
    T* add_component(Args&&... args) {
        static_assert(std::is_base_of_v<Component, T>);
        auto component = std::unique_ptr<T>(new T(*this, std::forward<Args>(args)...));
        T* result = component.get();
        components_.push_back(std::move(component));
        return result;
    }
    [[nodiscard]] std::size_t component_count() const noexcept { return components_.size(); }
    virtual void tick(float delta_seconds);
protected:
    void assign_id(EntityId id) noexcept { id_ = id; }
private:
    std::string name_;
    EntityId id_{};
    Transform transform_{};
    bool active_ = true;
    std::vector<std::unique_ptr<Component>> components_;
    friend class Level;
};

class Pawn : public Actor { public: using Actor::Actor; };

class PlayerController final {
public:
    [[nodiscard]] EntityId pawn() const noexcept { return pawn_; }
    [[nodiscard]] bool possess(EntityId pawn) noexcept;
    void unpossess() noexcept { pawn_ = {}; }
private:
    EntityId pawn_{};
};

class GameMode final {
public:
    [[nodiscard]] std::uint32_t player_controller_count() const noexcept { return static_cast<std::uint32_t>(controllers_.size()); }
    PlayerController& add_player_controller();
    [[nodiscard]] PlayerController* controller(std::uint32_t index) noexcept;
private:
    std::vector<PlayerController> controllers_;
};

class Level final {
public:
    explicit Level(std::string name = "Level");
    Level(const Level&) = delete;
    Level& operator=(const Level&) = delete;
    [[nodiscard]] std::string_view name() const noexcept { return name_; }
    template <typename T = Actor, typename... Args>
    T* spawn(Args&&... args) {
        static_assert(std::is_base_of_v<Actor, T>);
        auto actor = std::unique_ptr<T>(new T(std::forward<Args>(args)...));
        T* result = actor.get();
        const auto index = static_cast<std::uint32_t>(actors_.size());
        actor->assign_id({index, 1});
        actors_.push_back(std::move(actor));
        return result;
    }
    [[nodiscard]] Actor* find(EntityId id) noexcept;
    [[nodiscard]] const Actor* find(EntityId id) const noexcept;
    [[nodiscard]] std::size_t actor_count() const noexcept { return actors_.size(); }
    [[nodiscard]] bool destroy(EntityId id) noexcept;
    void tick(float delta_seconds);
private:
    std::string name_;
    std::vector<std::unique_ptr<Actor>> actors_;
};

class World final {
public:
    Level& create_level(std::string name);
    [[nodiscard]] Level* level(std::string_view name) noexcept;
    [[nodiscard]] std::size_t level_count() const noexcept { return levels_.size(); }
    void set_game_mode(std::unique_ptr<GameMode> mode) noexcept { game_mode_ = std::move(mode); }
    [[nodiscard]] GameMode* game_mode() noexcept { return game_mode_.get(); }
    void tick(float delta_seconds);
private:
    std::vector<std::unique_ptr<Level>> levels_;
    std::unique_ptr<GameMode> game_mode_;
};

} // namespace lsg::runtime
