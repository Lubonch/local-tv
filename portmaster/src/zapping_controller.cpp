#include "zapping_controller.hpp"

#include <algorithm>
#include <numeric>

namespace localtv {

ZappingController::ZappingController(uint32_t seed) : rng_(seed) {}

void ZappingController::set_channels(std::vector<Channel> channels) {
    channels_ = std::move(channels);
    decks_.clear();
    decks_.resize(channels_.size());
    current_channel_index_ = -1;
    current_media_uri_.clear();
    current_item_title_.clear();
    status_detail_.clear();
    ++generation_;

    if (channels_.empty()) {
        state_ = PlaybackState::NoSignal;
        status_detail_ = "No se encontraron canales";
    } else {
        state_ = PlaybackState::Idle;
    }
}

std::optional<ActivePlayback> ZappingController::current_playback() const {
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    ActivePlayback pb;
    pb.channel_index = current_channel_index_;
    pb.channel_number = ch.number;
    pb.channel_name = ch.name;
    pb.source_type = ch.source_type;
    pb.logo_path = ch.logo_path;
    pb.media_uri = current_media_uri_;
    pb.item_title = current_item_title_;
    pb.generation = generation_;
    return pb;
}

void ZappingController::ensure_deck_initialized(int channel_idx) {
    auto& deck = decks_[static_cast<size_t>(channel_idx)];
    if (deck.initialized) {
        return;
    }
    const auto& videos = channels_[static_cast<size_t>(channel_idx)].videos;
    deck.order.resize(videos.size());
    std::iota(deck.order.begin(), deck.order.end(), 0);
    std::shuffle(deck.order.begin(), deck.order.end(), rng_);
    deck.cursor = 0;
    deck.history.clear();
    deck.failed_in_pass = 0;
    deck.initialized = true;
}

void ZappingController::reshuffle_deck(int channel_idx, std::optional<size_t> avoid_first) {
    auto& deck = decks_[static_cast<size_t>(channel_idx)];
    const auto& videos = channels_[static_cast<size_t>(channel_idx)].videos;
    deck.order.resize(videos.size());
    std::iota(deck.order.begin(), deck.order.end(), 0);
    std::shuffle(deck.order.begin(), deck.order.end(), rng_);
    if (avoid_first.has_value() && deck.order.size() > 1 && deck.order.front() == *avoid_first) {
        std::swap(deck.order.front(), deck.order.back());
    }
    deck.cursor = 0;
}

std::optional<ActivePlayback> ZappingController::select_current_local_video() {
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    if (ch.videos.empty()) {
        state_ = PlaybackState::NoSignal;
        status_detail_ = "Sin videos en el canal";
        return std::nullopt;
    }
    auto& deck = decks_[static_cast<size_t>(current_channel_index_)];
    const size_t video_idx = deck.order[deck.cursor];
    if (deck.history.empty() || deck.history.back() != video_idx) {
        deck.history.push_back(video_idx);
        if (deck.history.size() > 128) {
            deck.history.erase(deck.history.begin());
        }
    }
    current_media_uri_ = ch.videos[video_idx];
    current_item_title_ = display_title_from_path(current_media_uri_);
    state_ = PlaybackState::Tuning;
    status_detail_.clear();
    return current_playback();
}

std::optional<ActivePlayback> ZappingController::tune_channel(int index) {
    if (channels_.empty()) {
        state_ = PlaybackState::NoSignal;
        status_detail_ = "No se encontraron canales";
        return std::nullopt;
    }
    if (index < 0 || static_cast<size_t>(index) >= channels_.size()) {
        return std::nullopt;
    }

    current_channel_index_ = index;
    ++generation_;  // Invalidates any in-flight async events from previous channel
    const Channel& ch = channels_[static_cast<size_t>(index)];

    if (ch.source_type == ChannelSourceType::Stream) {
        current_media_uri_ = ch.stream_url;
        current_item_title_ = ch.name;
        state_ = PlaybackState::Tuning;
        status_detail_.clear();
        return current_playback();
    }

    ensure_deck_initialized(index);
    auto& deck = decks_[static_cast<size_t>(index)];
    deck.failed_in_pass = 0;
    return select_current_local_video();
}

std::optional<ActivePlayback> ZappingController::channel_up() {
    if (channels_.empty()) return std::nullopt;
    int next = (current_channel_index_ < 0)
                   ? 0
                   : (current_channel_index_ + 1) % static_cast<int>(channels_.size());
    return tune_channel(next);
}

std::optional<ActivePlayback> ZappingController::channel_down() {
    if (channels_.empty()) return std::nullopt;
    const int n = static_cast<int>(channels_.size());
    int prev = (current_channel_index_ < 0) ? (n - 1) : ((current_channel_index_ - 1 + n) % n);
    return tune_channel(prev);
}

std::optional<ActivePlayback> ZappingController::next_video() {
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    if (ch.source_type != ChannelSourceType::Local || ch.videos.empty()) {
        return std::nullopt;
    }

    ensure_deck_initialized(current_channel_index_);
    auto& deck = decks_[static_cast<size_t>(current_channel_index_)];
    const size_t prev_video = deck.order[deck.cursor];
    ++deck.cursor;
    if (deck.cursor >= deck.order.size()) {
        reshuffle_deck(current_channel_index_, prev_video);
    }
    ++generation_;
    return select_current_local_video();
}

std::optional<ActivePlayback> ZappingController::previous_video() {
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    if (ch.source_type != ChannelSourceType::Local || ch.videos.empty()) {
        return std::nullopt;
    }

    auto& deck = decks_[static_cast<size_t>(current_channel_index_)];
    if (deck.history.size() <= 1) {
        return std::nullopt;
    }
    deck.history.pop_back();
    const size_t target_video = deck.history.back();

    // Sync cursor to target_video if present
    auto it = std::find(deck.order.begin(), deck.order.end(), target_video);
    if (it != deck.order.end()) {
        deck.cursor = static_cast<size_t>(std::distance(deck.order.begin(), it));
    }
    ++generation_;
    current_media_uri_ = ch.videos[target_video];
    current_item_title_ = display_title_from_path(current_media_uri_);
    state_ = PlaybackState::Tuning;
    status_detail_.clear();
    return current_playback();
}

void ZappingController::on_playback_started(uint64_t gen) {
    if (gen != generation_) return;
    state_ = PlaybackState::Playing;
    status_detail_.clear();
    if (current_channel_index_ >= 0 &&
        static_cast<size_t>(current_channel_index_) < decks_.size()) {
        decks_[static_cast<size_t>(current_channel_index_)].failed_in_pass = 0;
    }
}

void ZappingController::on_buffering(uint64_t gen, bool buffering) {
    if (gen != generation_) return;
    if (state_ == PlaybackState::NoSignal || state_ == PlaybackState::Paused) return;
    state_ = buffering ? PlaybackState::Tuning : PlaybackState::Playing;
}

void ZappingController::set_paused(bool paused) {
    if (state_ == PlaybackState::NoSignal || state_ == PlaybackState::Idle) return;
    state_ = paused ? PlaybackState::Paused : PlaybackState::Playing;
}

std::optional<ActivePlayback> ZappingController::on_video_eof(uint64_t gen) {
    if (gen != generation_) return std::nullopt;
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    if (ch.source_type == ChannelSourceType::Local) {
        return next_video();
    }
    // Stream dropped unexpectedly
    state_ = PlaybackState::NoSignal;
    status_detail_ = "Señal de stream interrumpida";
    return std::nullopt;
}

std::optional<ActivePlayback> ZappingController::on_playback_error(uint64_t gen,
                                                                   const std::string& reason) {
    if (gen != generation_) return std::nullopt;
    if (current_channel_index_ < 0 ||
        static_cast<size_t>(current_channel_index_) >= channels_.size()) {
        return std::nullopt;
    }
    const Channel& ch = channels_[static_cast<size_t>(current_channel_index_)];
    if (ch.source_type == ChannelSourceType::Stream) {
        state_ = PlaybackState::NoSignal;
        status_detail_ = reason.empty() ? "Stream no disponible" : reason;
        return std::nullopt;
    }

    auto& deck = decks_[static_cast<size_t>(current_channel_index_)];
    ++deck.failed_in_pass;
    if (deck.failed_in_pass >= ch.videos.size()) {
        state_ = PlaybackState::NoSignal;
        status_detail_ = reason.empty() ? "No se pudieron reproducir videos de este canal" : reason;
        return std::nullopt;
    }
    return next_video();
}

}  // namespace localtv
