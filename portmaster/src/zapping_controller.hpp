#pragma once

#include "channel.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

namespace localtv {

enum class PlaybackState {
    Idle,
    Tuning,
    Playing,
    Paused,
    NoSignal
};

struct ActivePlayback {
    int channel_index = -1;
    int channel_number = 0;
    std::string channel_name;
    ChannelSourceType source_type = ChannelSourceType::Local;
    std::string logo_path;
    std::string media_uri;
    std::string item_title;
    uint64_t generation = 0;
};

class ZappingController {
public:
    explicit ZappingController(uint32_t seed = std::random_device{}());

    void set_channels(std::vector<Channel> channels);

    const std::vector<Channel>& channels() const { return channels_; }
    size_t channel_count() const { return channels_.size(); }
    bool empty() const { return channels_.empty(); }

    int current_channel_index() const { return current_channel_index_; }
    PlaybackState state() const { return state_; }
    const std::string& status_detail() const { return status_detail_; }
    uint64_t generation() const { return generation_; }

    std::optional<ActivePlayback> current_playback() const;

    // Tunes directly to channel index [0, channel_count). Returns the playback target.
    std::optional<ActivePlayback> tune_channel(int index);

    // Cyclic CH+ / CH- zapping.
    std::optional<ActivePlayback> channel_up();
    std::optional<ActivePlayback> channel_down();

    // Local channel playlist navigation.
    std::optional<ActivePlayback> next_video();
    std::optional<ActivePlayback> previous_video();

    // Playback lifecycle hooks from mpv (generation must match current generation()).
    void on_playback_started(uint64_t gen);
    void on_buffering(uint64_t gen, bool buffering);
    void set_paused(bool paused);

    // Called on natural EOF of local video; advances to next video in channel.
    std::optional<ActivePlayback> on_video_eof(uint64_t gen);

    // Called on playback/network error. For local channels, skips to next playable video
    // until all videos in the channel fail (then transitions to NoSignal).
    // For stream channels, transitions immediately to NoSignal without blocking zapping.
    std::optional<ActivePlayback> on_playback_error(uint64_t gen, const std::string& reason);

private:
    struct LocalDeck {
        std::vector<size_t> order;
        size_t cursor = 0;
        std::vector<size_t> history;
        size_t failed_in_pass = 0;
        bool initialized = false;
    };

    void ensure_deck_initialized(int channel_idx);
    void reshuffle_deck(int channel_idx, std::optional<size_t> avoid_first);
    std::optional<ActivePlayback> select_current_local_video();

    std::vector<Channel> channels_;
    std::vector<LocalDeck> decks_;
    std::mt19937 rng_;

    int current_channel_index_ = -1;
    std::string current_media_uri_;
    std::string current_item_title_;
    PlaybackState state_ = PlaybackState::Idle;
    std::string status_detail_;
    uint64_t generation_ = 0;
};

}  // namespace localtv
