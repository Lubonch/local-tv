#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

struct mpv_handle;
struct mpv_render_context;

namespace localtv {

enum class MpvEventKind {
    Started,
    BufferingStart,
    BufferingEnd,
    Eof,
    Error
};

struct MpvEvent {
    MpvEventKind kind = MpvEventKind::Started;
    uint64_t generation = 0;
    std::string detail;
};

class MpvPlayer {
public:
    MpvPlayer() = default;
    ~MpvPlayer();

    MpvPlayer(const MpvPlayer&) = delete;
    MpvPlayer& operator=(const MpvPlayer&) = delete;

    // Must be called after an SDL OpenGL/GLES context is active.
    bool init(int initial_volume, int network_timeout_sec);
    void shutdown();

    void load_media(const std::string& uri, uint64_t generation, bool is_stream);
    void stop_playback();

    void set_paused(bool paused);
    bool is_paused() const { return paused_; }

    void set_volume(int volume);
    int volume() const { return volume_; }

    void set_muted(bool muted);
    bool is_muted() const { return muted_; }

    // Drains pending mpv events without blocking.
    std::vector<MpvEvent> poll_events();

    bool needs_render() const;
    void render_to_fbo(int fbo_id, int width, int height);

private:
    static void on_mpv_render_update(void* ctx);

    mpv_handle* mpv_ = nullptr;
    mpv_render_context* render_ctx_ = nullptr;
    uint64_t active_generation_ = 0;
    bool active_is_stream_ = false;
    bool command_acked_ = false;
    bool file_started_ = false;
    bool paused_ = false;
    bool muted_ = false;
    int volume_ = 100;
    std::atomic<bool> dirty_render_{false};
};

}  // namespace localtv
