#include "Video/HandposeVideoPreview.h"

#include "EngineUtils.h"
#include "FileMediaSource.h"
#include "HAL/FileManager.h"
#include "MediaPlate.h"
#include "MediaPlateComponent.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "UObject/UObjectGlobals.h"

#define LOCTEXT_NAMESPACE "HandposeVideoPreview"

namespace
{
constexpr const TCHAR* videoSettingsSection = TEXT("HandposeTimeline.VideoData");
constexpr const TCHAR* toucanPlateLabel = TEXT("ToucanSession_MediaPlate");

FString normalizeVideoName(const FString& name)
{
    FString normalized;
    normalized.Reserve(name.Len());
    for (TCHAR character : name)
    {
        if (FChar::IsAlnum(character))
        {
            normalized.AppendChar(FChar::ToLower(character));
        }
    }
    return normalized;
}

int32 scoreVideoName(const FString& animation, const FString& video)
{
    if (animation.IsEmpty() || video.IsEmpty())
    {
        return 0;
    }
    if (video.Contains(animation) || animation.Contains(video))
    {
        return 1000 + FMath::Min(animation.Len(), video.Len());
    }

    TArray<int32, TInlineAllocator<128>> previous;
    TArray<int32, TInlineAllocator<128>> current;
    previous.Init(0, video.Len() + 1);
    current.Init(0, video.Len() + 1);
    for (TCHAR character : animation)
    {
        for (int32 index = 0; index < video.Len(); ++index)
        {
            current[index + 1] = character == video[index]
                ? previous[index] + 1
                : FMath::Max(previous[index + 1], current[index]);
        }
        Swap(previous, current);
    }
    return FMath::RoundToInt(100.0f * previous.Last() / FMath::Max(animation.Len(), video.Len()));
}

FString findMatchingVideo(const FString& folder, const FString& animationName)
{
    const FString animation = normalizeVideoName(animationName);
    FString bestFile;
    int32 bestScore = 54;
    IFileManager::Get().IterateDirectoryRecursively(
        *folder, [&](const TCHAR* path, bool directory)
        {
            if (!directory)
            {
                const FString extension = FPaths::GetExtension(path).ToLower();
                if (extension == TEXT("mp4") || extension == TEXT("mov") ||
                    extension == TEXT("mxf") || extension == TEXT("avi"))
                {
                    const int32 score = scoreVideoName(animation, normalizeVideoName(FPaths::GetBaseFilename(path)));
                    if (score > bestScore)
                    {
                        bestScore = score;
                        bestFile = path;
                    }
                }
            }
            return true;
        });
    return bestFile;
}

UMediaPlateComponent* findDisplayPlate(UWorld* world, const FHandposeVideoSettings& settings)
{
    const AActor* selected = Cast<AActor>(settings.displayActor.ResolveObject());
    if (IsValid(selected) && selected->GetWorld() == world)
    {
        if (UMediaPlateComponent* plate = selected->FindComponentByClass<UMediaPlateComponent>())
        {
            return plate;
        }
    }
    if (!world || !settings.useToucanConfiguration)
    {
        return nullptr;
    }

    UMediaPlateComponent* firstPlate = nullptr;
    for (TActorIterator<AMediaPlate> it(world); it; ++it)
    {
        if (it->GetActorLabel() == toucanPlateLabel)
        {
            return it->MediaPlateComponent;
        }
        if (!firstPlate)
        {
            firstPlate = it->MediaPlateComponent;
        }
    }
    return firstPlate;
}
}

FString FHandposeVideoSettings::getFolder() const
{
    if (!useToucanConfiguration)
    {
        return folder;
    }
    FString toucanFolder;
    GConfig->GetString(
        TEXT("ToucanEditingSession"), TEXT("LastSelectedVideoFolder"), toucanFolder, GEditorPerProjectIni);
    return toucanFolder;
}

void FHandposeVideoSettings::restore()
{
    GConfig->GetBool(videoSettingsSection, TEXT("Enabled"), enabled, GEditorPerProjectIni);
    GConfig->GetBool(videoSettingsSection, TEXT("UseToucanConfiguration"), useToucanConfiguration, GEditorPerProjectIni);
    GConfig->GetString(videoSettingsSection, TEXT("Folder"), folder, GEditorPerProjectIni);
    FString actorPath;
    if (GConfig->GetString(videoSettingsSection, TEXT("DisplayActor"), actorPath, GEditorPerProjectIni))
    {
        displayActor = FSoftObjectPath(actorPath);
    }
}

void FHandposeVideoSettings::save() const
{
    GConfig->SetBool(videoSettingsSection, TEXT("Enabled"), enabled, GEditorPerProjectIni);
    GConfig->SetBool(videoSettingsSection, TEXT("UseToucanConfiguration"), useToucanConfiguration, GEditorPerProjectIni);
    GConfig->SetString(videoSettingsSection, TEXT("Folder"), *folder, GEditorPerProjectIni);
    GConfig->SetString(videoSettingsSection, TEXT("DisplayActor"), *displayActor.ToString(), GEditorPerProjectIni);
    GConfig->Flush(false, GEditorPerProjectIni);
}

FHandposeVideoPreview::FHandposeVideoPreview() = default;

FHandposeVideoPreview::~FHandposeVideoPreview()
{
    close();
}

void FHandposeVideoPreview::load(
    const FString& animationName, UWorld* world, const FHandposeVideoSettings& settings)
{
    close();
    if (!settings.enabled || animationName.IsEmpty())
    {
        return;
    }
    const FString folder = settings.getFolder();
    if (folder.IsEmpty() || !FPaths::DirectoryExists(folder))
    {
        status = LOCTEXT("InvalidFolder", "Video Data: choose an existing video folder.");
        return;
    }
    UMediaPlateComponent* plate = findDisplayPlate(world, settings);
    UMediaTexture* texture = plate ? plate->GetMediaTexture() : nullptr;
    if (!texture)
    {
        status = LOCTEXT("NoDisplay", "Video Data: select a Media Plate in the scene.");
        return;
    }
    videoPath = findMatchingVideo(folder, animationName);
    if (videoPath.IsEmpty())
    {
        status = LOCTEXT("NoMatch", "Video Data: no matching video found.");
        return;
    }

    player.Reset(NewObject<UMediaPlayer>(GetTransientPackage()));
    source.Reset(NewObject<UFileMediaSource>(GetTransientPackage()));
    source->SetFilePath(FPaths::ConvertRelativePathToFull(videoPath));
    displayTexture = texture;
    originalPlayer = texture->GetMediaPlayer();
    texture->SetMediaPlayer(player.Get());
    player->PlayOnOpen = false;
    if (!player->OpenSource(source.Get()))
    {
        close();
        status = LOCTEXT("OpenFailed", "Video Data: could not open the matched file.");
    }
}

void FHandposeVideoPreview::close()
{
    if (UMediaTexture* texture = displayTexture.Get(); texture && texture->GetMediaPlayer() == player.Get())
    {
        texture->SetMediaPlayer(originalPlayer.Get());
    }
    if (player.IsValid())
    {
        player->Close();
        player.Reset();
    }
    source.Reset();
    displayTexture.Reset();
    originalPlayer.Reset();
    pendingSeek.Reset();
    videoPath.Reset();
    status = LOCTEXT("NoAnimation", "Video Data: load an animation.");
    lastTimelineTime = -1.0f;
    followTimeline = true;
}

void FHandposeVideoPreview::tick(
    const float timelineTime, const float timelineRate, const bool timelinePlaying, const uint64 revision)
{
    if (!player.IsValid())
    {
        return;
    }
    if (!displayTexture.IsValid() || player->HasError())
    {
        close();
        status = LOCTEXT("PlaybackFailed", "Video Data: the video or display is unavailable.");
        return;
    }
    if (!isReady())
    {
        return;
    }
    if (followTimeline)
    {
        const double duration = player->GetDuration().GetTotalSeconds();
        const double targetTime = FMath::Clamp<double>(timelineTime, 0.0, FMath::Max(0.0, duration - 0.001));
        const bool changed = revision != lastRevision || lastTimelineTime < 0.0f;
        const bool canPlay = timelinePlaying && timelineTime < duration && player->SupportsRate(timelineRate, false);
        const float rate = canPlay ? timelineRate : 0.0f;
        if (!FMath::IsNearlyEqual(player->GetRate(), rate))
        {
            player->SetRate(rate);
        }
        const double drift = FMath::Abs(player->GetTime().GetTotalSeconds() - targetTime);
        if (changed || (canPlay && drift > 0.25) ||
            (!canPlay && !FMath::IsNearlyEqual(lastTimelineTime, timelineTime)))
        {
            pendingSeek = FTimespan::FromSeconds(targetTime);
        }
        lastTimelineTime = timelineTime;
        lastRevision = revision;
    }
    if (pendingSeek.IsSet() && player->Seek(pendingSeek.GetValue()))
    {
        pendingSeek.Reset();
    }
}

void FHandposeVideoPreview::seekFraction(const float fraction)
{
    if (isReady())
    {
        setFollowing(false);
        pendingSeek = player->GetDuration() * FMath::Clamp<double>(fraction, 0.0, 0.99999);
    }
}

void FHandposeVideoPreview::togglePlaying()
{
    if (isReady())
    {
        const bool wasPlaying = player->IsPlaying();
        setFollowing(false);
        if (wasPlaying)
        {
            player->Pause();
        }
        else
        {
            player->Play();
        }
    }
}

void FHandposeVideoPreview::setFollowing(const bool enabled)
{
    if (followTimeline != enabled)
    {
        followTimeline = enabled;
        lastTimelineTime = -1.0f;
        pendingSeek.Reset();
        if (!enabled && isReady())
        {
            player->Pause();
        }
    }
}

bool FHandposeVideoPreview::isReady() const
{
    return player.IsValid() && player->IsReady() && player->GetDuration() > FTimespan::Zero();
}

bool FHandposeVideoPreview::isPlaying() const
{
    return player.IsValid() && player->IsPlaying();
}

float FHandposeVideoPreview::getPositionFraction() const
{
    return isReady()
        ? FMath::Clamp<float>(
            player->GetTime().GetTotalSeconds() / player->GetDuration().GetTotalSeconds(),
            0.0f,
            1.0f)
        : 0.0f;
}

FText FHandposeVideoPreview::getStatus() const
{
    if (!player.IsValid())
    {
        return status;
    }
    if (!isReady())
    {
        return LOCTEXT("Opening", "Opening video...");
    }
    return FText::Format(
        LOCTEXT("VideoPosition", "{0}  {1} / {2}"),
        FText::FromString(FPaths::GetCleanFilename(videoPath)),
        FText::AsTimespan(player->GetTime()),
        FText::AsTimespan(player->GetDuration()));
}

#undef LOCTEXT_NAMESPACE
