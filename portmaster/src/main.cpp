#include "channel_scanner.hpp"
#include "config.hpp"
#include "display_backend.hpp"
#include "display_layout.hpp"
#include "gl2d_renderer.hpp"
#include "http_client.hpp"
#include "input_mapper.hpp"
#include "mpv_player.hpp"
#include "text_renderer.hpp"
#include "ui_renderer.hpp"
#include "weather_service.hpp"
#include "zapping_controller.hpp"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace {

std::string resolve_base_dir(const char* argv0) {
    namespace fs = std::filesystem;
    if (const char* env_dir = std::getenv("LOCALTV_BASE_DIR"); env_dir && *env_dir) {
        return std::string(env_dir);
    }
    std::error_code ec;
    fs::path exe = fs::canonical("/proc/self/exe", ec);
    if (!ec && exe.has_parent_path()) {
        return exe.parent_path().string();
    }
    if (argv0 && *argv0) {
        fs::path p(argv0);
        if (p.has_parent_path()) {
            return p.parent_path().string();
        }
    }
    return fs::current_path(ec).string();
}

}  // namespace

int main(int argc, char* argv[]) {
    using namespace localtv;

    const std::string base_dir = resolve_base_dir(argc > 0 ? argv[0] : nullptr);
    std::string config_path = (std::filesystem::path(base_dir) / "config.ini").string();
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--config") {
            config_path = argv[i + 1];
        }
    }

    const AppConfig config = load_config(config_path, base_dir, true);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        std::fprintf(stderr, "[main] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_ShowCursor(SDL_DISABLE);

    DisplayBackend display;
    if (!display.init(config)) {
        SDL_Quit();
        return 1;
    }

    Gl2dRenderer gl2d;
    if (!gl2d.init(display.is_gles())) {
        display.shutdown();
        SDL_Quit();
        return 1;
    }

    TextRenderer text;
    text.init(&gl2d, config.font_path, base_dir);

    UiRenderer ui;
    ui.init(&gl2d, &text);

    MpvPlayer player;
    if (!player.init(config.initial_volume, config.network_timeout_sec)) {
        ui.shutdown();
        text.shutdown();
        gl2d.shutdown();
        display.shutdown();
        SDL_Quit();
        return 1;
    }

    // Open all connected SDL2 GameControllers
    std::vector<SDL_GameController*> controllers;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            if (auto* ctrl = SDL_GameControllerOpen(i)) {
                controllers.push_back(ctrl);
                std::fprintf(stderr, "[input] GameController #%d: '%s'\n",
                             i, SDL_GameControllerName(ctrl) ? SDL_GameControllerName(ctrl) : "unknown");
            }
        }
    }
    const int num_touch = SDL_GetNumTouchDevices();
    std::fprintf(stderr, "[input] controllers=%zu touch_devices=%d\n", controllers.size(), num_touch);

    const char* raw_drv = SDL_GetCurrentVideoDriver();
    std::string video_drv_lower = raw_drv ? raw_drv : "";
    for (char& c : video_drv_lower) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    const bool is_kmsdrm = (video_drv_lower == "kmsdrm");

    // Discover local folder channels & M3U playlists
    ScanResult scan = scan_channels_directory(config.channels_dir);
    std::fprintf(stderr, "[scan] dir=%s local=%d stream=%d skipped_empty=%d\n",
                 config.channels_dir.c_str(),
                 scan.local_channel_count,
                 scan.stream_channel_count,
                 scan.skipped_empty_folders);

    ZappingController zapper;
    zapper.set_channels(std::move(scan.channels));

    // Offline-first background weather thread
    auto http_client = std::make_shared<CurlHttpClient>();
    WeatherService weather(config, http_client);
    weather.start();

    InputMapper input(config.stick_deadzone);

    bool running = true;
    bool osd_grid_open = false;
    int grid_focus = 0;
    int grid_scroll_px = 0;
    uint32_t banner_until_ms = 0;
    uint32_t volume_until_ms = 0;
    GridMetrics last_grid_metrics;

    // Touch drag tracking for bottom-screen / OSD grid
    bool touch_active = false;
    bool touch_dragged = false;
    float touch_start_y = 0.0f;
    int touch_start_scroll = 0;

    auto start_playback = [&](const std::optional<ActivePlayback>& pb, uint32_t now_ms) {
        if (!pb) {
            player.stop_playback();
            return;
        }
        grid_focus = pb->channel_index;
        banner_until_ms = now_ms + static_cast<uint32_t>(config.banner_duration_ms);
        player.load_media(pb->media_uri,
                          pb->generation,
                          pb->source_type == ChannelSourceType::Stream);
    };

    if (!zapper.empty()) {
        start_playback(zapper.tune_channel(0), SDL_GetTicks());
    }

    auto dispatch_action = [&](InputAction action, uint32_t now_ms) {
        const bool grid_interactive = display.is_dual_screen() || osd_grid_open;
        const int total_ch = static_cast<int>(zapper.channel_count());

        switch (action) {
            case InputAction::Quit:
                running = false;
                break;
            case InputAction::ChannelUp:
                start_playback(zapper.channel_up(), now_ms);
                break;
            case InputAction::ChannelDown:
                start_playback(zapper.channel_down(), now_ms);
                break;
            case InputAction::GridToggle:
                if (!display.is_dual_screen()) {
                    osd_grid_open = !osd_grid_open;
                    if (osd_grid_open && zapper.current_channel_index() >= 0) {
                        grid_focus = zapper.current_channel_index();
                    }
                }
                break;
            case InputAction::GridClose:
                if (!display.is_dual_screen()) {
                    osd_grid_open = false;
                }
                break;
            case InputAction::GridUp:
                if (grid_interactive && total_ch > 0) {
                    grid_focus = (grid_focus - 1 + total_ch) % total_ch;
                    grid_scroll_px = compute_grid_scroll_offset(
                        grid_focus, grid_scroll_px,
                        last_grid_metrics.list_height, last_grid_metrics.row_height, total_ch);
                } else {
                    start_playback(zapper.channel_down(), now_ms);
                }
                break;
            case InputAction::GridDown:
                if (grid_interactive && total_ch > 0) {
                    grid_focus = (grid_focus + 1) % total_ch;
                    grid_scroll_px = compute_grid_scroll_offset(
                        grid_focus, grid_scroll_px,
                        last_grid_metrics.list_height, last_grid_metrics.row_height, total_ch);
                } else {
                    start_playback(zapper.channel_up(), now_ms);
                }
                break;
            case InputAction::GridSelect:
                if (grid_interactive && total_ch > 0) {
                    start_playback(zapper.tune_channel(grid_focus), now_ms);
                    if (!display.is_dual_screen()) {
                        osd_grid_open = false;
                    }
                }
                break;
            case InputAction::VideoNext:
                if (auto pb = zapper.next_video()) {
                    start_playback(pb, now_ms);
                }
                break;
            case InputAction::VideoPrev:
                if (auto pb = zapper.previous_video()) {
                    start_playback(pb, now_ms);
                }
                break;
            case InputAction::TogglePause:
                player.set_paused(!player.is_paused());
                zapper.set_paused(player.is_paused());
                break;
            case InputAction::VolumeUp:
                player.set_muted(false);
                player.set_volume(player.volume() + 5);
                volume_until_ms = now_ms + 2000;
                break;
            case InputAction::VolumeDown:
                player.set_muted(false);
                player.set_volume(player.volume() - 5);
                volume_until_ms = now_ms + 2000;
                break;
            case InputAction::ToggleMute:
                player.set_muted(!player.is_muted());
                volume_until_ms = now_ms + 2000;
                break;
            case InputAction::None:
                break;
        }
    };

    float analog_left_y = 0.0f;

    // Bottom-window dirty tracking avoids double-VSync stall on DualWindow KMSDRM displays
    int bottom_dirty_frames = 3;
    int prev_bot_active_ch = -2;
    int prev_bot_focus = -2;
    int prev_bot_scroll = -1;
    size_t prev_bot_count = 0;
    std::string prev_bot_title;
    uint32_t prev_bot_pulse_bucket = 0;

    while (running) {
        const uint32_t now_ms = SDL_GetTicks();

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;

                case SDL_CONTROLLERDEVICEADDED:
                    if (SDL_IsGameController(ev.cdevice.which)) {
                        if (auto* ctrl = SDL_GameControllerOpen(ev.cdevice.which)) {
                            controllers.push_back(ctrl);
                        }
                    }
                    break;

                case SDL_CONTROLLERDEVICEREMOVED: {
                    const SDL_JoystickID removed_id = ev.cdevice.which;
                    controllers.erase(
                        std::remove_if(controllers.begin(), controllers.end(),
                                       [removed_id](SDL_GameController* ctrl) {
                                           SDL_Joystick* joy = SDL_GameControllerGetJoystick(ctrl);
                                           if (joy && SDL_JoystickInstanceID(joy) == removed_id) {
                                               SDL_GameControllerClose(ctrl);
                                               return true;
                                           }
                                           return false;
                                       }),
                        controllers.end());
                    break;
                }

                case SDL_CONTROLLERBUTTONDOWN:
                case SDL_CONTROLLERBUTTONUP: {
                    const bool pressed = (ev.type == SDL_CONTROLLERBUTTONDOWN);
                    if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) {
                        if (input.on_select_state(pressed) == InputAction::Quit) {
                            dispatch_action(InputAction::Quit, now_ms);
                            break;
                        }
                        if (pressed && !display.is_dual_screen()) {
                            dispatch_action(InputAction::GridToggle, now_ms);
                        }
                        break;
                    }
                    if (ev.cbutton.button == SDL_CONTROLLER_BUTTON_START) {
                        if (input.on_start_state(pressed) == InputAction::Quit) {
                            dispatch_action(InputAction::Quit, now_ms);
                            break;
                        }
                        if (pressed) {
                            dispatch_action(InputAction::TogglePause, now_ms);
                        }
                        break;
                    }
                    if (!pressed) break;
                    switch (ev.cbutton.button) {
                        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                            dispatch_action(InputAction::ChannelUp, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                            dispatch_action(InputAction::ChannelDown, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_UP:
                            dispatch_action(InputAction::GridUp, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                            dispatch_action(InputAction::GridDown, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                            dispatch_action(InputAction::VideoNext, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                            dispatch_action(InputAction::VideoPrev, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_A:
                            dispatch_action(InputAction::GridSelect, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_B:
                            dispatch_action(InputAction::GridClose, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_Y:
                            dispatch_action(InputAction::GridToggle, now_ms);
                            break;
                        case SDL_CONTROLLER_BUTTON_X:
                            dispatch_action(InputAction::TogglePause, now_ms);
                            break;
                        default:
                            break;
                    }
                    break;
                }

                case SDL_CONTROLLERAXISMOTION:
                    if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) {
                        analog_left_y = static_cast<float>(ev.caxis.value) / 32767.0f;
                    } else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
                        const float norm = static_cast<float>(ev.caxis.value) / 32767.0f;
                        if (auto act = input.update_left_trigger(norm); act != InputAction::None) {
                            dispatch_action(act, now_ms);
                        }
                    } else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                        const float norm = static_cast<float>(ev.caxis.value) / 32767.0f;
                        if (auto act = input.update_right_trigger(norm); act != InputAction::None) {
                            dispatch_action(act, now_ms);
                        }
                    }
                    break;

                case SDL_KEYDOWN:
                    if (ev.key.repeat &&
                        ev.key.keysym.sym != SDLK_UP &&
                        ev.key.keysym.sym != SDLK_DOWN) {
                        break;
                    }
                    switch (ev.key.keysym.sym) {
                        case SDLK_ESCAPE:
                            if (osd_grid_open) dispatch_action(InputAction::GridClose, now_ms);
                            else dispatch_action(InputAction::Quit, now_ms);
                            break;
                        case SDLK_q:
                            dispatch_action(InputAction::Quit, now_ms);
                            break;
                        case SDLK_PAGEDOWN:
                            dispatch_action(InputAction::ChannelUp, now_ms);
                            break;
                        case SDLK_PAGEUP:
                            dispatch_action(InputAction::ChannelDown, now_ms);
                            break;
                        case SDLK_UP:
                            dispatch_action(InputAction::GridUp, now_ms);
                            break;
                        case SDLK_DOWN:
                            dispatch_action(InputAction::GridDown, now_ms);
                            break;
                        case SDLK_RETURN:
                        case SDLK_KP_ENTER:
                            dispatch_action(InputAction::GridSelect, now_ms);
                            break;
                        case SDLK_g:
                            dispatch_action(InputAction::GridToggle, now_ms);
                            break;
                        case SDLK_RIGHT:
                            dispatch_action(InputAction::VideoNext, now_ms);
                            break;
                        case SDLK_LEFT:
                            dispatch_action(InputAction::VideoPrev, now_ms);
                            break;
                        case SDLK_SPACE:
                            dispatch_action(InputAction::TogglePause, now_ms);
                            break;
                        case SDLK_EQUALS:
                        case SDLK_PLUS:
                        case SDLK_KP_PLUS:
                            dispatch_action(InputAction::VolumeUp, now_ms);
                            break;
                        case SDLK_MINUS:
                        case SDLK_KP_MINUS:
                            dispatch_action(InputAction::VolumeDown, now_ms);
                            break;
                        case SDLK_m:
                            dispatch_action(InputAction::ToggleMute, now_ms);
                            break;
                        default:
                            break;
                    }
                    break;

                case SDL_FINGERDOWN:
                case SDL_FINGERMOTION:
                case SDL_FINGERUP: {
                    const bool grid_interactive = display.is_dual_screen() || osd_grid_open;
                    if (!grid_interactive) break;
                    // On Wayland/X11 multi-window, ignore touches targeting the top video window.
                    // On KMSDRM (e.g., BananaOS RG DS), SDL_evdev delivers touch with windowID=0 or focused window.
                    if (!is_kmsdrm &&
                        display.plan().mode == ResolvedDisplayMode::DualWindow &&
                        ev.tfinger.windowID != 0 &&
                        ev.tfinger.windowID == display.top_window_id()) {
                        break;
                    }
                    // On dual-touch KMSDRM (RG DS: touch 0 = top DSI-2, touch 1 = bottom DSI-1),
                    // ignore touches on the video panel so only the grid panel controls the grid.
                    if (is_kmsdrm &&
                        display.plan().mode == ResolvedDisplayMode::DualWindow &&
                        SDL_GetNumTouchDevices() >= 2 &&
                        ev.tfinger.touchId == SDL_GetTouchDevice(config.swap_screens ? 1 : 0)) {
                        break;
                    }
                    const Rect bot_vp = display.current_bottom_viewport();
                    float px = ev.tfinger.x * static_cast<float>(bot_vp.w);
                    float py = ev.tfinger.y * static_cast<float>(bot_vp.h);
                    if (display.plan().mode == ResolvedDisplayMode::StackedCanvas) {
                        const int total_h = display.top_surface_height();
                        py = ev.tfinger.y * static_cast<float>(total_h) - static_cast<float>(bot_vp.y);
                        if (py < 0.0f || py > static_cast<float>(bot_vp.h)) {
                            if (ev.type == SDL_FINGERDOWN) break;
                        }
                    }
                    (void)px;
                    const int total_ch = static_cast<int>(zapper.channel_count());
                    const int max_scroll = std::max(
                        0, total_ch * last_grid_metrics.row_height - last_grid_metrics.list_height);

                    if (ev.type == SDL_FINGERDOWN) {
                        touch_active = true;
                        touch_dragged = false;
                        touch_start_y = py;
                        touch_start_scroll = grid_scroll_px;
                    } else if (ev.type == SDL_FINGERMOTION && touch_active) {
                        const float dy = py - touch_start_y;
                        if (std::abs(dy) > 10.0f) {
                            touch_dragged = true;
                        }
                        if (touch_dragged) {
                            grid_scroll_px = std::clamp(
                                touch_start_scroll - static_cast<int>(dy), 0, max_scroll);
                        }
                    } else if (ev.type == SDL_FINGERUP && touch_active) {
                        touch_active = false;
                        if (!touch_dragged) {
                            const int hit = grid_hit_test(
                                static_cast<int>(py),
                                last_grid_metrics.list_top_y,
                                last_grid_metrics.list_height,
                                last_grid_metrics.row_height,
                                grid_scroll_px,
                                total_ch);
                            if (hit >= 0) {
                                grid_focus = hit;
                                dispatch_action(InputAction::GridSelect, now_ms);
                            }
                        }
                    }
                    break;
                }

                default:
                    break;
            }
        }

        // Poll analog vertical stick with deadzone + controlled repeat
        if (InputAction stick_action = input.update_vertical_axis(analog_left_y, now_ms);
            stick_action != InputAction::None) {
            dispatch_action(stick_action, now_ms);
        }

        // Process async libmpv playback events
        for (const auto& mev : player.poll_events()) {
            switch (mev.kind) {
                case MpvEventKind::Started:
                    zapper.on_playback_started(mev.generation);
                    break;
                case MpvEventKind::BufferingStart:
                    zapper.on_buffering(mev.generation, true);
                    break;
                case MpvEventKind::BufferingEnd:
                    zapper.on_buffering(mev.generation, false);
                    break;
                case MpvEventKind::Eof:
                    if (auto next_pb = zapper.on_video_eof(mev.generation)) {
                        start_playback(next_pb, now_ms);
                    }
                    break;
                case MpvEventKind::Error:
                    if (auto next_pb = zapper.on_playback_error(mev.generation, mev.detail)) {
                        start_playback(next_pb, now_ms);
                    }
                    break;
            }
        }

        // Render Top Screen (Video + HUD) and Bottom Screen / OSD (Channel Grid)
        const auto current_pb = zapper.current_playback();
        HudRenderState hud_state;
        hud_state.playback = current_pb;
        hud_state.playback_state = zapper.state();
        hud_state.status_detail = zapper.status_detail();
        hud_state.channels_dir = config.channels_dir;
        hud_state.weather = weather.current();
        hud_state.show_banner = (now_ms < banner_until_ms);
        hud_state.show_volume_osd = (now_ms < volume_until_ms);
        hud_state.volume = player.volume();
        hud_state.muted = player.is_muted();
        hud_state.now_ms = now_ms;

        GridRenderState grid_state;
        grid_state.channels = &zapper.channels();
        grid_state.active_channel_index = zapper.current_channel_index();
        grid_state.focused_index = grid_focus;
        grid_state.scroll_offset_px = grid_scroll_px;
        grid_state.active_item_title = current_pb ? current_pb->item_title : "";
        grid_state.is_osd_overlay = !display.is_dual_screen();
        grid_state.has_touch = (SDL_GetNumTouchDevices() > 0);
        grid_state.now_ms = now_ms;

        if (display.make_top_current()) {
            const Rect top_vp = display.current_top_viewport();
            const int top_surf_h = display.top_surface_height();

            if (display.plan().mode == ResolvedDisplayMode::StackedCanvas) {
                gl2d.begin_viewport(0, 0, top_vp.w, top_surf_h, top_surf_h);
                gl2d.clear(Color{0.0f, 0.0f, 0.0f, 1.0f});

                if (zapper.state() != PlaybackState::NoSignal &&
                    display.ensure_video_fbo(top_vp.w, top_vp.h)) {
                    player.render_to_fbo(static_cast<int>(display.video_fbo()), top_vp.w, top_vp.h);
                    gl2d.begin_viewport(top_vp.x, top_vp.y, top_vp.w, top_vp.h, top_surf_h);
                    gl2d.draw_texture(display.video_fbo_texture(),
                                      0.0f, 0.0f,
                                      static_cast<float>(top_vp.w),
                                      static_cast<float>(top_vp.h));
                }
                ui.render_hud(top_vp, top_surf_h, hud_state);

                const Rect bot_vp = display.current_bottom_viewport();
                last_grid_metrics = ui.render_channel_grid(bot_vp, top_surf_h, grid_state);
                display.swap_top();
            } else {
                gl2d.begin_viewport(top_vp.x, top_vp.y, top_vp.w, top_vp.h, top_surf_h);
                gl2d.clear(Color{0.0f, 0.0f, 0.0f, 1.0f});
                if (zapper.state() != PlaybackState::NoSignal) {
                    player.render_to_fbo(0, top_vp.w, top_vp.h);
                }
                ui.render_hud(top_vp, top_surf_h, hud_state);

                if (!display.is_dual_screen() && osd_grid_open) {
                    last_grid_metrics = ui.render_channel_grid(top_vp, top_surf_h, grid_state);
                }
                display.swap_top();

                if (display.plan().mode == ResolvedDisplayMode::DualWindow) {
                    const uint32_t pulse_bucket = now_ms / 250;
                    if (grid_state.active_channel_index != prev_bot_active_ch ||
                        grid_state.focused_index != prev_bot_focus ||
                        grid_state.scroll_offset_px != prev_bot_scroll ||
                        zapper.channel_count() != prev_bot_count ||
                        grid_state.active_item_title != prev_bot_title ||
                        pulse_bucket != prev_bot_pulse_bucket) {
                        prev_bot_active_ch = grid_state.active_channel_index;
                        prev_bot_focus = grid_state.focused_index;
                        prev_bot_scroll = grid_state.scroll_offset_px;
                        prev_bot_count = zapper.channel_count();
                        prev_bot_title = grid_state.active_item_title;
                        prev_bot_pulse_bucket = pulse_bucket;
                        bottom_dirty_frames = std::max(bottom_dirty_frames, 2);
                    }
                    if (bottom_dirty_frames > 0 && display.make_bottom_current()) {
                        const Rect bot_vp = display.current_bottom_viewport();
                        const int bot_surf_h = display.bottom_surface_height();
                        gl2d.begin_viewport(bot_vp.x, bot_vp.y, bot_vp.w, bot_vp.h, bot_surf_h);
                        gl2d.clear(Color{0.04f, 0.04f, 0.04f, 1.0f});
                        last_grid_metrics = ui.render_channel_grid(bot_vp, bot_surf_h, grid_state);
                        display.swap_bottom();
                        --bottom_dirty_frames;
                    }
                }
            }
        }

        const uint32_t frame_ms = SDL_GetTicks() - now_ms;
        if (frame_ms < 16) {
            SDL_Delay(16 - frame_ms);
        }
    }

    weather.stop();
    for (auto* ctrl : controllers) {
        SDL_GameControllerClose(ctrl);
    }
    player.shutdown();
    ui.shutdown();
    text.shutdown();
    gl2d.shutdown();
    display.shutdown();
    SDL_Quit();
    return 0;
}
