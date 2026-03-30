#pragma once

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#endif

#define STATUS_STOPPED 0
#define STATUS_PLAYING 1
#define STATUS_PAUSED  2

typedef struct {
    const char *title;
    const char *artist;
    const char *album;
    int64_t duration;
    const unsigned char *thumbnail_data;
    int thumbnail_size;
} MediaInfo;

typedef struct {
    int status;
    int64_t position;
} StatusInfo;

typedef void (*MediaCallback)(const MediaInfo *info);
typedef void (*StatusCallback)(const StatusInfo *info);

#ifdef __cplusplus
extern "C" {
#endif

EXPORT void SetMediaCallback(MediaCallback mediaCallback, StatusCallback statusCallback);

EXPORT int StartListening(void);

EXPORT void StopListening(void);

EXPORT int GetMedia(const MediaInfo *out);

EXPORT void Play(void);

EXPORT void Pause(void);

EXPORT void Next(void);

EXPORT void Previous(void);

EXPORT void ChangePosition(int64_t tick);

#ifdef __cplusplus
}
#endif
