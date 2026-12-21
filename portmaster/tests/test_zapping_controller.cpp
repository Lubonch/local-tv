#include "zapping_controller.hpp"
#include "test_framework.hpp"

#include <set>

using namespace localtv;

namespace {

std::vector<Channel> make_sample_channels() {
    Channel c1;
    c1.id = "local:Dibujos";
    c1.number = 1;
    c1.name = "Dibujos";
    c1.source_type = ChannelSourceType::Local;
    c1.videos = {"/ch/Dibujos/a.mp4", "/ch/Dibujos/b.mp4", "/ch/Dibujos/c.mp4"};

    Channel c2;
    c2.id = "stream:live:1";
    c2.number = 2;
    c2.name = "Noticias Live";
    c2.source_type = ChannelSourceType::Stream;
    c2.stream_url = "https://example.com/live.m3u8";

    return {c1, c2};
}

}  // namespace

TEST_CASE(zapping_cyclic_wrap_and_generation_bump) {
    ZappingController zap(42);
    zap.set_channels(make_sample_channels());

    auto p0 = zap.tune_channel(0);
    EXPECT_TRUE(p0.has_value());
    EXPECT_EQ(p0->channel_index, 0);
    const uint64_t g0 = p0->generation;

    auto p1 = zap.channel_up();
    EXPECT_TRUE(p1.has_value());
    EXPECT_EQ(p1->channel_index, 1);
    EXPECT_TRUE(p1->generation > g0);

    // Wrap around from last -> first
    auto p2 = zap.channel_up();
    EXPECT_TRUE(p2.has_value());
    EXPECT_EQ(p2->channel_index, 0);

    // Wrap around from first -> last
    auto p3 = zap.channel_down();
    EXPECT_TRUE(p3.has_value());
    EXPECT_EQ(p3->channel_index, 1);

    // Stale error from previous generation must be ignored
    auto stale = zap.on_playback_error(g0, "stale error");
    EXPECT_FALSE(stale.has_value());
    EXPECT_TRUE(zap.state() == PlaybackState::Tuning);
}

TEST_CASE(zapping_local_shuffle_no_repeat_within_cycle) {
    ZappingController zap(1234);
    zap.set_channels(make_sample_channels());

    auto first = zap.tune_channel(0);
    EXPECT_TRUE(first.has_value());

    std::set<std::string> seen;
    seen.insert(first->media_uri);
    auto second = zap.next_video();
    EXPECT_TRUE(second.has_value());
    seen.insert(second->media_uri);
    auto third = zap.next_video();
    EXPECT_TRUE(third.has_value());
    seen.insert(third->media_uri);

    // All 3 distinct videos played before repeating
    EXPECT_EQ(seen.size(), size_t{3});

    // Next cycle starts without immediately repeating the last played video
    auto fourth = zap.next_video();
    EXPECT_TRUE(fourth.has_value());
    EXPECT_TRUE(fourth->media_uri != third->media_uri);

    // Previous video goes back cleanly
    auto back = zap.previous_video();
    EXPECT_TRUE(back.has_value());
    EXPECT_EQ(back->media_uri, third->media_uri);
}

TEST_CASE(zapping_skips_unreadable_local_videos_and_handles_stream_errors) {
    ZappingController zap(7);
    zap.set_channels(make_sample_channels());

    auto p = zap.tune_channel(0);
    EXPECT_TRUE(p.has_value());

    // First 2 failures skip to next video
    auto retry1 = zap.on_playback_error(p->generation, "bad file 1");
    EXPECT_TRUE(retry1.has_value());
    auto retry2 = zap.on_playback_error(retry1->generation, "bad file 2");
    EXPECT_TRUE(retry2.has_value());
    // Third failure exhausts all 3 videos -> NoSignal
    auto exhausted = zap.on_playback_error(retry2->generation, "bad file 3");
    EXPECT_FALSE(exhausted.has_value());
    EXPECT_TRUE(zap.state() == PlaybackState::NoSignal);

    // Zapping to stream works immediately even after NoSignal
    auto stream = zap.tune_channel(1);
    EXPECT_TRUE(stream.has_value());
    EXPECT_TRUE(zap.state() == PlaybackState::Tuning);
    auto stream_fail = zap.on_playback_error(stream->generation, "offline");
    EXPECT_FALSE(stream_fail.has_value());
    EXPECT_TRUE(zap.state() == PlaybackState::NoSignal);
}
