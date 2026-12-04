#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtr.h"

class AActor;
class UFileMediaSource;
class UMediaPlayer;
class UMediaTexture;
class UWorld;

struct FHandposeVideoSettings
{
    bool enabled = false;
    bool useToucanConfiguration = false;
    FSoftObjectPath displayActor;
    FString folder;

    FString getFolder() const;
    void restore();
    void save() const;
};

class FHandposeVideoPreview
{
public:
    FHandposeVideoPreview();
    ~FHandposeVideoPreview();

    void load(const FString& animationName, UWorld* world, const FHandposeVideoSettings& settings);
    void close();
    void tick(float timelineTime, float timelineRate, bool timelinePlaying, uint64 revision);
    void seekFraction(float fraction);
    void togglePlaying();
    void setFollowing(bool enabled);
    bool isFollowing() const { return followTimeline; }
    bool isPlaying() const;
    bool isReady() const;
    float getPositionFraction() const;
    FText getStatus() const;

private:
    TStrongObjectPtr<UMediaPlayer> player;
    TStrongObjectPtr<UFileMediaSource> source;
    TWeakObjectPtr<UMediaTexture> displayTexture;
    TWeakObjectPtr<UMediaPlayer> originalPlayer;
    FText status;
    FString videoPath;
    bool followTimeline = true;
    float lastTimelineTime = -1.0f;
    uint64 lastRevision = 0;
    TOptional<FTimespan> pendingSeek;
};
