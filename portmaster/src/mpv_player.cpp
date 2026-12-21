#include "mpv_player.hpp"

#include <SDL.h>
#include <mpv/client.h>
#include <mpv/render_gl.h>

#include <algorithm>
#include <clocale>
#include <cstdio>

namespace localtv {
namespace {

void* sdl_get_proc_address(void* /*ctx*/, const char* name) {
    return SDL_GL_GetProcAddress(name);
}

}  // namespace

MpvPlayer::~MpvPlayer() {
    shutdown();
}

void MpvPlayer::on_mpv_render_update(void* ctx) {
    auto* self = static_cast<MpvPlayer*>(ctx);
    if (self) {
        self->dirty_render_.store(true, std::memory_order_release);
    }
}

bool MpvPlayer::init(int initial_volume, int network_timeout_sec) {
    // libmpv requires C numeric locale
    std::setlocale(LC_NUMERIC, "C");

    mpv_ = mpv_create();
    if (!mpv_) {
        std::fprintf(stderr, "[mpv] mpv_create failed\n");
        return false;
    }

    mpv_set_option_string(mpv_, "vo", "libmpv");
    mpv_set_option_string(mpv_, "hwdec", "auto-safe");
    mpv_set_option_string(mpv_, "osc", "no");
    mpv_set_option_string(mpv_, "osd-level", "0");
    mpv_set_option_string(mpv_, "keep-open", "no");
    mpv_set_option_string(mpv_, "sub-auto", "no");
    mpv_set_option_string(mpv_, "sid", "no");
    mpv_set_option_string(mpv_, "idle", "yes");
    mpv_set_option_string(mpv_, "cache", "yes");
    mpv_set_option_string(mpv_, "demuxer-max-bytes", "32MiB");
    mpv_set_option_string(mpv_, "demuxer-max-back-bytes", "8MiB");

    const std::string timeout_str = std::to_string(std::clamp(network_timeout_sec, 3, 60));
    mpv_set_option_string(mpv_, "network-timeout", timeout_str.c_str());

    if (mpv_initialize(mpv_) < 0) {
        std::fprintf(stderr, "[mpv] mpv_initialize failed\n");
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
        return false;
    }

    mpv_observe_property(mpv_, 1, "paused-for-cache", MPV_FORMAT_FLAG);

    mpv_opengl_init_params gl_init{};
    gl_init.get_proc_address = sdl_get_proc_address;
    gl_init.get_proc_address_ctx = nullptr;
    int advanced_control = 0;
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_API_TYPE, const_cast<char*>(MPV_RENDER_API_TYPE_OPENGL)},
        {MPV_RENDER_PARAM_OPENGL_INIT_PARAMS, &gl_init},
        {MPV_RENDER_PARAM_ADVANCED_CONTROL, &advanced_control},
        {MPV_RENDER_PARAM_INVALID, nullptr}
    };

    if (mpv_render_context_create(&render_ctx_, mpv_, params) < 0) {
        std::fprintf(stderr, "[mpv] mpv_render_context_create failed\n");
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
        return false;
    }

    mpv_render_context_set_update_callback(render_ctx_, &MpvPlayer::on_mpv_render_update, this);

    set_volume(initial_volume);
    return true;
}

void MpvPlayer::shutdown() {
    if (render_ctx_) {
        mpv_render_context_set_update_callback(render_ctx_, nullptr, nullptr);
        mpv_render_context_free(render_ctx_);
        render_ctx_ = nullptr;
    }
    if (mpv_) {
        mpv_terminate_destroy(mpv_);
        mpv_ = nullptr;
    }
}

void MpvPlayer::load_media(const std::string& uri, uint64_t generation, bool is_stream) {
    if (!mpv_) return;
    active_generation_ = generation;
    active_is_stream_ = is_stream;
    command_acked_ = false;
    file_started_ = false;
    paused_ = false;

    int pause_flag = 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &pause_flag);

    const char* cmd[] = {"loadfile", uri.c_str(), "replace", nullptr};
    mpv_command_async(mpv_, generation, cmd);
}

void MpvPlayer::stop_playback() {
    if (!mpv_) return;
    ++active_generation_;
    command_acked_ = false;
    file_started_ = false;
    const char* cmd[] = {"stop", nullptr};
    mpv_command_async(mpv_, 0, cmd);
}

void MpvPlayer::set_paused(bool paused) {
    if (!mpv_) return;
    paused_ = paused;
    int flag = paused ? 1 : 0;
    mpv_set_property_async(mpv_, 0, "pause", MPV_FORMAT_FLAG, &flag);
}

void MpvPlayer::set_volume(int volume) {
    volume_ = std::clamp(volume, 0, 100);
    if (!mpv_) return;
    double vol = static_cast<double>(volume_);
    mpv_set_property_async(mpv_, 0, "volume", MPV_FORMAT_DOUBLE, &vol);
}

void MpvPlayer::set_muted(bool muted) {
    muted_ = muted;
    if (!mpv_) return;
    int flag = muted ? 1 : 0;
    mpv_set_property_async(mpv_, 0, "mute", MPV_FORMAT_FLAG, &flag);
}

std::vector<MpvEvent> MpvPlayer::poll_events() {
    std::vector<MpvEvent> out;
    if (!mpv_) return out;

    while (true) {
        mpv_event* ev = mpv_wait_event(mpv_, 0.0);
        if (!ev || ev->event_id == MPV_EVENT_NONE) {
            break;
        }
        switch (ev->event_id) {
            case MPV_EVENT_COMMAND_REPLY: {
                if (ev->reply_userdata == active_generation_ && active_generation_ != 0) {
                    if (ev->error < 0) {
                        const char* err_str = mpv_error_string(ev->error);
                        out.push_back(MpvEvent{
                            MpvEventKind::Error,
                            active_generation_,
                            err_str ? std::string(err_str) : "Error al cargar medio"
                        });
                    } else {
                        command_acked_ = true;
                        file_started_ = false;
                    }
                }
                break;
            }
            case MPV_EVENT_START_FILE: {
                if (command_acked_) {
                    file_started_ = true;
                }
                break;
            }
            case MPV_EVENT_FILE_LOADED: {
                if (command_acked_ && file_started_) {
                    std::fprintf(stderr, "[mpv] playback started (gen=%llu)\n",
                                 static_cast<unsigned long long>(active_generation_));
                    out.push_back(MpvEvent{MpvEventKind::Started, active_generation_, ""});
                }
                break;
            }
            case MPV_EVENT_PROPERTY_CHANGE: {
                if (!command_acked_ || !file_started_) break;
                auto* prop = static_cast<mpv_event_property*>(ev->data);
                if (prop && prop->format == MPV_FORMAT_FLAG && prop->data) {
                    int buffering = *static_cast<int*>(prop->data);
                    out.push_back(MpvEvent{
                        buffering ? MpvEventKind::BufferingStart : MpvEventKind::BufferingEnd,
                        active_generation_,
                        ""
                    });
                }
                break;
            }
            case MPV_EVENT_END_FILE: {
                if (!command_acked_ || !file_started_) break;
                auto* ef = static_cast<mpv_event_end_file*>(ev->data);
                if (!ef) break;
                if (ef->reason == MPV_END_FILE_REASON_EOF) {
                    file_started_ = false;
                    out.push_back(MpvEvent{MpvEventKind::Eof, active_generation_, ""});
                } else if (ef->reason == MPV_END_FILE_REASON_ERROR) {
                    file_started_ = false;
                    const char* err_str = mpv_error_string(ef->error);
                    std::fprintf(stderr, "[mpv] playback error (gen=%llu): %s\n",
                                 static_cast<unsigned long long>(active_generation_),
                                 err_str ? err_str : "unknown");
                    std::string detail = active_is_stream_
                                             ? "No se pudo conectar al stream"
                                             : (err_str ? std::string(err_str) : "Error de reproducción");
                    out.push_back(MpvEvent{MpvEventKind::Error, active_generation_, detail});
                }
                // MPV_END_FILE_REASON_STOP / REDIRECT / QUIT are expected on zap and ignored.
                break;
            }
            default:
                break;
        }
    }
    return out;
}

bool MpvPlayer::needs_render() const {
    return dirty_render_.load(std::memory_order_acquire);
}

void MpvPlayer::render_to_fbo(int fbo_id, int width, int height) {
    if (!render_ctx_ || width <= 0 || height <= 0) return;
    dirty_render_.store(false, std::memory_order_release);

    mpv_opengl_fbo fbo{fbo_id, width, height, 0};
    // Default framebuffer (fbo_id == 0) needs flip_y = 1.
    // Offscreen FBO textures drawn via Gl2dRenderer (top-left v=0) need flip_y = 0.
    int flip_y = (fbo_id == 0) ? 1 : 0;
    mpv_render_param params[] = {
        {MPV_RENDER_PARAM_OPENGL_FBO, &fbo},
        {MPV_RENDER_PARAM_FLIP_Y, &flip_y},
        {MPV_RENDER_PARAM_INVALID, nullptr}
    };
    mpv_render_context_render(render_ctx_, params);
}

}  // namespace localtv
