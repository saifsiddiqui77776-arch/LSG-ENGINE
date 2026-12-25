#include "lsg/core/allocator.hpp"
#include "lsg/core/assert.hpp"
#include "lsg/core/containers.hpp"
#include "lsg/core/core.hpp"
#include "lsg/core/jobs.hpp"
#include "lsg/core/log.hpp"
#include "lsg/core/math.hpp"
#include "lsg/core/serialization.hpp"
#include "lsg/renderer/rhi.hpp"
#include "lsg/renderer/shader.hpp"
#include "lsg/renderer/render_graph.hpp"
#include "lsg/renderer/camera.hpp"
#include "lsg/renderer/frustum.hpp"
#include "lsg/renderer/light.hpp"
#include "lsg/renderer/shadow.hpp"
#include "lsg/renderer/post_process.hpp"
#include "lsg/renderer/scalability.hpp"
#include "lsg/editor/editor.hpp"
#include "lsg/editor/touch_input.hpp"
#include "lsg/runtime/runtime.hpp"
#include "lsg/runtime/world.hpp"
#include "lsg/platform/platform.hpp"

#if defined(LSG_HAS_IMGUI)
#include <imgui.h>
#endif

#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int failures = 0;

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        ++failures;
    }
}

void capture_log(lsg::core::LogLevel level, std::string_view text, void* context) noexcept {
    auto* count = static_cast<int*>(context);
    if (level == lsg::core::LogLevel::warning && text == "captured") {
        ++*count;
    }
}

void increment(void* context) noexcept {
    ++*static_cast<int*>(context);
}

} // namespace

int main() {
    constexpr auto version = lsg::core::engine_version();
    check(version.major == 0 && version.minor == 1 && version.patch == 0,
          "engine version is stable");
    check(lsg::core::engine_name() == "LSG ENGINE", "engine name is available");
    check(lsg::runtime::runtime_module_available(), "runtime module links to core");

    lsg::platform::EventQueue<2> events;
    const lsg::platform::Event pointer{
        lsg::platform::EventType::pointer, 1, 12, 34, 0.5F};
    check(events.pending() == 0 && events.capacity() == 2,
          "platform event queue starts empty with a fixed capacity");
    check(events.publish(pointer) && events.publish({lsg::platform::EventType::key, 4}),
          "platform event queue accepts available events");
    check(!events.publish({}), "platform event queue rejects overflow");
    lsg::platform::Event received{};
    check(events.poll(received) && received.type == lsg::platform::EventType::pointer &&
              received.code == 1 && received.x == 12 && received.y == 34,
          "platform event queue preserves event data and FIFO order");
    check(events.poll(received) && received.type == lsg::platform::EventType::key &&
              !events.poll(received),
          "platform event queue drains and reports empty");

    std::vector<std::byte> minimal_spirv(24, std::byte{0});
    const std::array<std::uint32_t, 6> spirv_words{
        0x07230203U, 0x00010000U, 0U, 1U, 0U, 0x00010000U};
    std::memcpy(minimal_spirv.data(), spirv_words.data(), minimal_spirv.size());
    check(lsg::renderer::validate_spirv(minimal_spirv) == lsg::renderer::ShaderStatus::ok,
          "SPIR-V structural validator accepts a minimal instruction stream");
    auto malformed_spirv = minimal_spirv;
    malformed_spirv[20] = std::byte{0};
    malformed_spirv[21] = std::byte{0};
    malformed_spirv[22] = std::byte{0};
    malformed_spirv[23] = std::byte{0};
    check(lsg::renderer::validate_spirv(malformed_spirv) ==
              lsg::renderer::ShaderStatus::invalid_instruction,
          "SPIR-V validator rejects zero-length instructions");
    check(lsg::renderer::validate_spirv({}) == lsg::renderer::ShaderStatus::empty,
          "SPIR-V validator rejects empty modules explicitly");

    lsg::renderer::RenderGraph graph;
    const auto scene_color = graph.add_resource({"SceneColor", lsg::renderer::GraphResourceState::undefined, false});
    const auto swapchain = graph.add_resource({"Swapchain", lsg::renderer::GraphResourceState::color_target, true});
    const auto opaque_pass = graph.add_pass("Opaque", {{scene_color, lsg::renderer::GraphAccess::write,
        lsg::renderer::GraphResourceState::color_target}});
    const auto composite_pass = graph.add_pass("Composite", {
        {scene_color, lsg::renderer::GraphAccess::read, lsg::renderer::GraphResourceState::shader_read},
        {swapchain, lsg::renderer::GraphAccess::write, lsg::renderer::GraphResourceState::color_target}});
    check(graph.depends_on(composite_pass, opaque_pass) == lsg::renderer::GraphStatus::ok,
          "render graph records explicit pass dependency");
    lsg::renderer::CompiledGraph compiled_graph;
    check(graph.compile(compiled_graph) == lsg::renderer::GraphStatus::ok &&
              compiled_graph.passes.size() == 2 && compiled_graph.passes[0].id == opaque_pass &&
              compiled_graph.passes[1].id == composite_pass &&
              compiled_graph.passes[0].transitions.size() == 1,
          "render graph topologically orders passes and plans state transitions");
    lsg::renderer::RenderGraph cyclic_graph;
    const auto first = cyclic_graph.add_pass("First", {});
    const auto second = cyclic_graph.add_pass("Second", {});
    (void)cyclic_graph.depends_on(first, second);
    (void)cyclic_graph.depends_on(second, first);
    check(cyclic_graph.compile(compiled_graph) == lsg::renderer::GraphStatus::cycle,
          "render graph rejects dependency cycles");
    lsg::renderer::RenderGraph invalid_graph;
    const auto empty_resource = invalid_graph.add_resource({"Uninitialized", {}, false});
    (void)invalid_graph.add_pass("InvalidRead", {{empty_resource,
        lsg::renderer::GraphAccess::read, lsg::renderer::GraphResourceState::shader_read}});
    check(invalid_graph.compile(compiled_graph) == lsg::renderer::GraphStatus::read_before_write,
          "render graph rejects reads before first write");

    lsg::renderer::ClusterGrid clusters;
    check(clusters.configure({2, 2, 2, 1}), "cluster grid configures bounded dimensions");
    const auto cluster_result = clusters.build({{0, 1, 0, 0, 0, 0, 10},
                                                 {0, 0, 0, 0, 0, 0, 11},
                                                 {5, 6, 0, 0, 0, 0, 12}});
    const auto* cluster00 = clusters.cluster(0, 0, 0);
    const auto* cluster10 = clusters.cluster(1, 0, 0);
    check(cluster_result.assigned_lights == 2 && cluster_result.overflow_assignments == 1 &&
              cluster00 != nullptr && cluster00->light_ids.size() == 1 && cluster10 != nullptr &&
              cluster10->light_ids.size() == 1,
          "cluster builder assigns projected bounds and reports bounded overflow");
    check(clusters.cluster(2, 0, 0) == nullptr && !clusters.configure({0, 1, 1, 1}),
          "cluster grid rejects invalid dimensions and out-of-range queries");

    lsg::renderer::Camera camera;
    camera.aspect_ratio = 1.0F;
    const auto planes = lsg::renderer::extract_frustum_planes(camera.view_projection_matrix());
    check(lsg::renderer::box_in_frustum(planes, {0.0F, 0.0F, -2.0F}, {0.25F, 0.25F, 0.25F}) &&
              !lsg::renderer::box_in_frustum(planes, {100.0F, 0.0F, -2.0F}, {0.25F, 0.25F, 0.25F}),
          "camera frustum includes visible boxes and rejects distant side boxes");
    camera.set_look_at({0.0F, 0.0F, 0.0F});
    check(std::isfinite(camera.view_projection_matrix().elements[0]),
          "camera look-at and view-projection matrices remain finite");

    lsg::renderer::LightManager light_manager({1, 1, 1, 1});
    lsg::renderer::Light directional{};
    directional.type = lsg::renderer::LightType::directional;
    std::uint32_t directional_id = UINT32_MAX;
    check(light_manager.add(directional, &directional_id) == lsg::renderer::LightStatus::ok &&
              directional_id == 0 && light_manager.get(directional_id) != nullptr,
          "light manager creates and retrieves a directional light");
    check(light_manager.add(directional) == lsg::renderer::LightStatus::capacity_reached,
          "light manager enforces per-type capacity");
    lsg::renderer::Light spot{};
    spot.type = lsg::renderer::LightType::spot;
    spot.direction = {0.0F, -1.0F, 0.0F};
    check(light_manager.add(spot) == lsg::renderer::LightStatus::ok,
          "light manager accepts valid spot light parameters");
    spot.inner_angle_deg = 50.0F;
    spot.outer_angle_deg = 20.0F;
    check(light_manager.add(spot) == lsg::renderer::LightStatus::invalid_argument,
          "light manager rejects invalid spot cone ordering");
    check(light_manager.remove(1) == lsg::renderer::LightStatus::ok &&
              light_manager.get(1) == nullptr,
          "light manager removes lights and validates indices");

    lsg::renderer::ShadowPlanner shadow_planner;
    lsg::renderer::ShadowPlan shadow_plan;
    lsg::renderer::ShadowConfig shadow_config{};
    const std::vector<lsg::renderer::Light> shadow_lights{
        lsg::renderer::Light{lsg::renderer::LightType::point},
        lsg::renderer::Light{lsg::renderer::LightType::spot},
        lsg::renderer::Light{lsg::renderer::LightType::directional}};
    check(shadow_planner.build(shadow_config, shadow_lights, shadow_plan) ==
              lsg::renderer::ShadowStatus::ok && shadow_plan.cascades.size() == 4 &&
              shadow_plan.cascades.front().near_distance == shadow_config.camera_near &&
              shadow_plan.cascades.back().far_distance == shadow_config.camera_far &&
              shadow_plan.local_lights.size() == 2,
          "shadow planner creates ordered cascades and bounded local assignments");
    shadow_config.split_lambda = 2.0F;
    check(shadow_planner.build(shadow_config, shadow_lights, shadow_plan) ==
              lsg::renderer::ShadowStatus::invalid_config,
          "shadow planner rejects invalid cascade configuration");

    lsg::renderer::PostProcessPlanner post_process;
    lsg::renderer::PostProcessSettings post_settings{};
    post_settings.bloom_enabled = true;
    post_settings.ssao_enabled = true;
    post_settings.fog_enabled = true;
    post_settings.antialiasing = lsg::renderer::AntiAliasingMode::fxaa;
    std::vector<lsg::renderer::PostProcessPass> post_plan;
    check(post_process.build(post_settings, post_plan) ==
              lsg::renderer::PostProcessStatus::ok && post_plan.size() == 5 &&
              post_plan.front() == lsg::renderer::PostProcessPass::ssao &&
              post_plan.back() == lsg::renderer::PostProcessPass::tonemap,
          "post-process planner orders enabled effects and ends with tonemapping");
    post_settings.fog_density = -1.0F;
    check(post_process.build(post_settings, post_plan) ==
              lsg::renderer::PostProcessStatus::invalid_settings,
          "post-process planner rejects invalid numeric settings");

    const std::vector<lsg::renderer::LodLevel> lods{{100.0F, 0}, {20.0F, 1}, {0.0F, 2}};
    check(lsg::renderer::select_lod(lods, 55.0F) == 1 &&
              lsg::renderer::select_lod(lods, 4.0F) == 2,
          "LOD selector chooses threshold levels with a final fallback");
    lsg::renderer::OcclusionState occlusion{};
    check(lsg::renderer::update_occlusion_state(occlusion, true, 2) &&
              !lsg::renderer::update_occlusion_state(occlusion, true, 2) &&
              lsg::renderer::update_occlusion_state(occlusion, false, 2),
          "occlusion state requires consecutive results and recovers visibility");
    lsg::renderer::DynamicResolutionController resolution({16.0F, 0.5F, 1.0F, 0.1F, 1.0F, 2});
    (void)resolution.add_frame_time(22.0F);
    (void)resolution.add_frame_time(22.0F);
    check(resolution.scale() < 1.0F,
          "dynamic resolution lowers scale after sustained over-budget samples");
    const auto low_preset = lsg::renderer::scalability_preset(lsg::renderer::ScalabilityLevel::low);
    const auto high_preset = lsg::renderer::scalability_preset(lsg::renderer::ScalabilityLevel::high);
    check(low_preset.render_scale < high_preset.render_scale &&
              low_preset.shadow_resolution < high_preset.shadow_resolution,
          "scalability presets provide ordered low and high resource budgets");

    lsg::platform::set_display_density(2.5F);
    check(lsg::platform::display_density() == 2.5F,
          "display density setter accepts phone density");
    lsg::platform::set_display_density(-1.0F);
    check(lsg::platform::display_density() == 2.5F,
          "display density setter rejects invalid values");
    lsg::platform::set_display_density(100.0F);
    check(lsg::platform::display_density() == 4.0F,
          "display density setter clamps to supported range");

    lsg::editor::TouchGesture tap_gesture(2.0F);
    const auto touch_down = tap_gesture.on_down(120.0F, 240.0F);
    check(touch_down.position_changed && touch_down.action == lsg::editor::TouchAction::none,
          "touch down positions the pointer without clicking");
    const auto touch_slop = tap_gesture.on_move(125.0F, 245.0F);
    check(touch_slop.action == lsg::editor::TouchAction::none && !touch_slop.position_changed,
          "touch movement inside slop stays a pending tap");
    const auto touch_tap = tap_gesture.on_up(125.0F, 245.0F);
    check(touch_tap.action == lsg::editor::TouchAction::tap,
          "touch release inside slop emits a tap");

    lsg::editor::TouchGesture scroll_gesture(2.0F);
    (void)scroll_gesture.on_down(300.0F, 500.0F);
    (void)scroll_gesture.on_move(300.0F, 470.0F);
    const auto touch_scroll = scroll_gesture.on_move(300.0F, 420.0F);
    check(touch_scroll.action == lsg::editor::TouchAction::scroll &&
              touch_scroll.delta_y == -50.0F && scroll_gesture.scrolling(),
          "touch drag beyond slop emits scroll deltas");
    const auto touch_release = scroll_gesture.on_up(300.0F, 420.0F);
    check(touch_release.action == lsg::editor::TouchAction::none && !scroll_gesture.tracking(),
          "touch drag release never emits a tap");

#if defined(LSG_HAS_IMGUI)
    check(lsg::editor::ui_framework_available(), "optional Dear ImGui framework reports available");
    lsg::editor::apply_editor_theme(2.0F);
    ImGuiContext* imgui_context = ImGui::CreateContext();
    check(imgui_context != nullptr, "Dear ImGui context can be created");
    if (imgui_context != nullptr) {
        lsg::editor::apply_editor_theme(2.0F);
        const auto& style = ImGui::GetStyle();
        const auto window_bg = style.Colors[ImGuiCol_WindowBg];
        const auto header_active = style.Colors[ImGuiCol_HeaderActive];
        check(window_bg.x < 0.1F && window_bg.z > window_bg.x,
              "editor theme uses a near-black window background");
        check(header_active.z > header_active.x,
              "editor theme uses blue selection highlights");
        check(style.FramePadding.y >= 30.0F && style.ScrollbarSize >= 30.0F,
              "editor theme scales touch controls with display density");
        ImGui::DestroyContext(imgui_context);
    }
#else
    check(!lsg::editor::ui_framework_available(), "disabled Dear ImGui framework is reported unavailable");
#endif

    lsg::renderer::VulkanRhi host_rhi;
    check(host_rhi.initialize(nullptr) == lsg::renderer::RhiStatus::unavailable &&
              !host_rhi.ready() && std::strstr(host_rhi.last_error(), "Android") != nullptr,
          "host RHI reports Vulkan Android surface as unavailable with an error detail");
    check(host_rhi.initialize(nullptr, {0, 0, 0}) == lsg::renderer::RhiStatus::invalid_argument &&
              std::strstr(host_rhi.last_error(), "max_frames_in_flight") != nullptr,
          "RHI rejects invalid frame configuration before platform setup");
    check(host_rhi.draw_frame(nullptr, nullptr) == lsg::renderer::RhiStatus::unavailable &&
              std::strstr(host_rhi.last_error(), "Android") != nullptr,
          "host RHI draw reports unavailable with an error detail");

    struct TickCounter final : lsg::runtime::Component {
        explicit TickCounter(lsg::runtime::Actor& owner, int& count) : Component(owner), count_(count) {}
        void tick(float) override { ++count_; }
        int& count_;
    };
    lsg::runtime::World world;
    auto& level = world.create_level("Main");
    auto* pawn = level.spawn<lsg::runtime::Pawn>("Player");
    const auto pawn_id = pawn->id();
    int tick_count = 0;
    auto* counter = pawn->add_component<TickCounter>(tick_count);
    auto* second_counter = pawn->add_component<TickCounter>(tick_count);
    second_counter->set_enabled(false);
    auto game_mode = std::make_unique<lsg::runtime::GameMode>();
    auto& controller = game_mode->add_player_controller();
    check(controller.possess(pawn->id()), "controller possesses a valid pawn id");
    world.set_game_mode(std::move(game_mode));
    world.tick(1.0F / 60.0F);
    check(tick_count == 1 && counter->owner().id() == pawn->id(),
          "world ticks enabled actor components only");
    pawn->set_active(false);
    world.tick(1.0F / 60.0F);
    check(tick_count == 1, "inactive actor does not tick");
    check(level.find(pawn_id) == pawn && level.destroy(pawn_id) &&
              level.find(pawn_id) == nullptr,
          "level resolves and destroys actors by generation id");
    check(level.spawn("Replacement")->id().index != pawn_id.index,
          "destroyed slots are not immediately reused");
    check(world.level_count() == 1 && world.level("Main") == &level &&
              world.game_mode()->controller(0) != nullptr,
          "world exposes levels and game mode controller");

    constexpr std::array<lsg::core::PropertyDescriptor, 2> properties{{
        {"enabled", lsg::core::PropertyKind::boolean, 1},
        {"score", lsg::core::PropertyKind::signed_integer, 1},
    }};
    const lsg::core::TypeDescriptor reflected{"TestActor", 2, properties};
    const std::array enabled{std::byte{1}};
    const std::array score{std::byte{42}, std::byte{0}, std::byte{0}, std::byte{0}};
    const std::array<lsg::core::FieldView, 2> source_fields{{
        {"enabled", lsg::core::ValueKind::boolean, enabled},
        {"score", lsg::core::ValueKind::signed_integer, score},
    }};
    const lsg::core::DocumentView source{"TestActor", 2, source_fields};
    std::vector<std::byte> encoded;
    check(lsg::core::encode_document(source, 256, encoded) == lsg::core::SerializationError::none,
          "versioned document encodes");
    std::vector<lsg::core::FieldView> decoded;
    std::string_view decoded_type;
    std::uint32_t decoded_version = 0;
    check(lsg::core::decode_document(encoded, 256, 8, decoded, decoded_type, decoded_version) ==
              lsg::core::SerializationError::none && decoded_type == "TestActor" &&
              decoded_version == 2 && decoded.size() == 2,
          "document decodes with type, version and field views");
    check(lsg::core::validate_document(reflected, decoded_version, decoded) ==
              lsg::core::SerializationError::none,
          "decoded fields validate against explicit reflection metadata");
    check(lsg::core::decode_document(encoded, encoded.size() - 1, 8, decoded, decoded_type,
                                     decoded_version) == lsg::core::SerializationError::buffer_limit,
          "decoder enforces caller byte limit");
    check(lsg::core::validate_document(reflected, 3, source_fields) ==
              lsg::core::SerializationError::unsupported_version,
          "future schema versions are rejected");

    int log_count = 0;
    lsg::core::set_log_sink(capture_log, &log_count);
    lsg::core::log_message(lsg::core::LogLevel::warning, "captured");
    check(log_count == 1, "log sink receives level, message and context");
    lsg::core::set_log_sink(nullptr);

    std::vector<int, lsg::core::HeapAllocator<int>> allocated{1, 2, 3};
    check(allocated.size() == 3 && allocated[2] == 3,
          "heap allocator works with standard vector");

    lsg::core::FixedStack<int, 2> stack;
    int popped = 0;
    check(stack.empty() && !stack.try_pop(popped), "empty stack rejects pop");
    check(stack.try_push(7) && stack.try_push(9), "stack accepts values up to capacity");
    check(!stack.try_push(11) && stack.full(), "stack reports capacity exhaustion");
    check(stack.try_pop(popped) && popped == 9, "stack pops last value first");

    const lsg::core::Vec3 x{1.0F, 0.0F, 0.0F};
    const lsg::core::Vec3 y{0.0F, 1.0F, 0.0F};
    const auto z = lsg::core::cross(x, y);
    check(z.x == 0.0F && z.y == 0.0F && z.z == 1.0F,
          "cross product follows right-handed axes");
    check(std::abs(lsg::core::length({3.0F, 4.0F, 0.0F}) - 5.0F) < 0.0001F,
          "vector length is correct");
    check(lsg::core::normalize_or_zero({}) == lsg::core::Vec3{},
          "zero vector normalization is safe");
    const auto identity = lsg::core::Mat4::identity();
    check(identity.elements[0] == 1.0F && identity.elements[15] == 1.0F &&
              identity.elements[1] == 0.0F,
          "matrix identity is column-major");

    int jobs_run = 0;
    lsg::core::JobQueue jobs(2);
    check(jobs.capacity() == 2 && jobs.pending() == 0, "job queue starts empty");
    check(jobs.submit(increment, &jobs_run) && jobs.submit(increment, &jobs_run),
          "job queue accepts up to capacity");
    check(!jobs.submit(increment, &jobs_run), "job queue rejects overflow");
    check(jobs.run_one() && jobs.run_one() && !jobs.run_one(),
          "job queue drains in bounded steps");
    check(jobs_run == 2 && jobs.pending() == 0, "job callbacks execute");

    if (failures != 0) {
        std::fprintf(stderr, "%d core test(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
