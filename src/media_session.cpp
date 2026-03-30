#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <string>
#include <vector>
#include <mutex>

#include "exports.hpp"

namespace Media = winrt::Windows::Media::Control;
namespace Streams = winrt::Windows::Storage::Streams;

static MediaCallback g_media_callback = nullptr;
static StatusCallback g_status_callback = nullptr;
static Media::GlobalSystemMediaTransportControlsSessionManager g_manager{nullptr};
static Media::GlobalSystemMediaTransportControlsSession g_session{nullptr};
static std::mutex g_mutex;
static std::string g_buf_title;
static std::string g_buf_artist;
static std::string g_buf_album;
static std::vector<uint8_t> g_buf_thumbnail;

static winrt::event_token g_tok_media;
static winrt::event_token g_tok_playback;
static winrt::event_token g_tok_session;

static std::string ToUTF8(const winrt::hstring &s) {
    return winrt::to_string(s);
}

static void LoadThumbnail(const Streams::IRandomAccessStreamReference &ref) {
    try {
        auto stream = ref.OpenReadAsync().get();
        uint64_t size = stream.Size();
        if (size == 0) return;

        Streams::Buffer buffer(size);
        std::ignore = stream.ReadAsync(buffer, size, Streams::InputStreamOptions::None).get();

        auto bytes = buffer.data();
        uint32_t length = buffer.Length();
        g_buf_thumbnail.assign(bytes, bytes + length);
    } catch (...) {
        g_buf_title.clear();
    }
}

static auto toSeconds = [](winrt::Windows::Foundation::TimeSpan t) -> double {
    return static_cast<double>(t.count()) / 10000000.0;
};

static void FireMediaCallback(const Media::GlobalSystemMediaTransportControlsSession &session) {
    if (!g_media_callback) return;

    MediaInfo mediaInfo{};
    try {
        auto props = session.TryGetMediaPropertiesAsync().get();

        std::lock_guard<std::mutex> lock(g_mutex);

        g_buf_title = ToUTF8(props.Title());
        g_buf_artist = ToUTF8(props.Artist());
        g_buf_album = ToUTF8(props.AlbumTitle());

        mediaInfo.title = g_buf_title.c_str();
        mediaInfo.artist = g_buf_artist.c_str();
        mediaInfo.album = g_buf_album.c_str();

        auto thumb = props.Thumbnail();
        if (!thumb) return;

        g_buf_thumbnail.clear();
        LoadThumbnail(thumb);
        if (g_buf_thumbnail.empty()) return;

        mediaInfo.thumbnail_data = g_buf_thumbnail.data();
        mediaInfo.thumbnail_size = static_cast<int>(g_buf_thumbnail.size());
    } catch (...) {
        std::lock_guard lock(g_mutex);
        g_buf_title = g_buf_artist = g_buf_album = "";
        mediaInfo.title = mediaInfo.artist = mediaInfo.album = "";
    }

    {
        auto timeline = session.GetTimelineProperties();

        mediaInfo.duration = static_cast<int64_t>(toSeconds(timeline.EndTime()));
    }

    g_media_callback(&mediaInfo);
}

static void FireStatusCallback(const Media::GlobalSystemMediaTransportControlsSession &session) {
    if (!g_status_callback) return;

    StatusInfo statusInfo{};
    statusInfo.status = STATUS_STOPPED;

    {
        auto playback = session.GetPlaybackInfo();
        auto s = playback.PlaybackStatus();
        using PS = Media::GlobalSystemMediaTransportControlsSessionPlaybackStatus;

        switch (s) {
            case PS::Playing: statusInfo.status = STATUS_PLAYING;
                break;
            case PS::Paused: statusInfo.status = STATUS_PAUSED;
                break;
            default: statusInfo.status = STATUS_STOPPED;
                break;
        }
    }

    auto timeline = session.GetTimelineProperties();

    statusInfo.position = static_cast<int64_t>(toSeconds(timeline.Position()));
    g_status_callback(&statusInfo);
}

static void UnsubscribeSession() {
    if (!g_session) return;

    g_session.MediaPropertiesChanged(g_tok_media);
    g_session.PlaybackInfoChanged(g_tok_playback);

    g_session = nullptr;
}

static void SubscribeSession(const Media::GlobalSystemMediaTransportControlsSession &session) {
    UnsubscribeSession();
    g_session = session;

    g_tok_media = session.MediaPropertiesChanged(
        [session](const auto &, const auto &) {
            FireMediaCallback(session);
        });

    g_tok_playback = session.PlaybackInfoChanged(
        [session](const auto &, const auto &) {
            FireStatusCallback(session);
        });
}

static void OnSessionChanged(
    const Media::GlobalSystemMediaTransportControlsSessionManager &manager,
    winrt::Windows::Foundation::IInspectable const &) {
    if (const auto session = manager.GetCurrentSession()) {
        SubscribeSession(session);
        FireMediaCallback(session);
        FireStatusCallback(session);
    } else {
        if (g_status_callback) {
            StatusInfo empty{};
            empty.status = STATUS_STOPPED;
            g_status_callback(&empty);
        }
    }
}


extern "C" {
static void SetMediaCallback(MediaCallback mediaCallback, StatusCallback statusCallback) {
    g_media_callback = mediaCallback;
    g_status_callback = statusCallback;
}

int StartListening(void) {
    try {
        winrt::init_apartment(winrt::apartment_type::multi_threaded);

        g_manager = Media::GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();

        g_tok_session = g_manager.CurrentSessionChanged(OnSessionChanged);

        if (const auto session = g_manager.GetCurrentSession()) {
            SubscribeSession(session);
            FireMediaCallback(session);
            FireStatusCallback(session);
        }

        return 0;
    } catch (...) {
        return -1;
    }
}

void StopListening(void) {
    UnsubscribeSession();

    if (g_manager) {
        g_manager.CurrentSessionChanged(g_tok_session);
        g_manager = nullptr;
    }

    winrt::uninit_apartment();
}

int GetMedia(const MediaInfo *out) {
    if (!g_session || !out) return 0;
    try {
        FireMediaCallback(g_session);
        return 1;
    } catch (...) {
        return -1;
    }
}

void Play(void) {
    if (!g_session) return;
    std::ignore = g_session.TryPlayAsync().get();
}

void Pause(void) {
    if (!g_session) return;
    std::ignore = g_session.TryPauseAsync().get();
}

void Next(void) {
    if (!g_session) return;
    std::ignore = g_session.TrySkipNextAsync().get();
}

void Previous(void) {
    if (!g_session) return;
    std::ignore = g_session.TrySkipPreviousAsync().get();
}

void ChangePosition(int64_t tick) {
    if (!g_session) return;
    std::ignore = g_session.TryChangePlaybackPositionAsync(tick).get();
}
}
