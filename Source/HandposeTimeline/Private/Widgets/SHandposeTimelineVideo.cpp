#include "Widgets/SHandposeTimelineWidget.h"

#include "Animation/AnimSequenceBase.h"
#include "DesktopPlatformModule.h"
#include "Editor.h"
#include "Engine/Selection.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "IDesktopPlatform.h"
#include "MediaPlateComponent.h"
#include "Misc/Paths.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "SHandposeTimelineVideo"

FReply SHandposeTimelineWidget::onVideoDataClicked()
{
    if (const TSharedPtr<SWindow> existing = videoSettingsWindow.Pin())
    {
        existing->BringToFront(true);
        return FReply::Handled();
    }

    const TSharedRef<FHandposeVideoSettings> draft = MakeShared<FHandposeVideoSettings>(videoSettings);
    const TSharedRef<SWindow> window = SNew(SWindow)
        .Title(LOCTEXT("Title", "Video Data"))
        .SizingRule(ESizingRule::Autosized)
        .SupportsMaximize(false)
        .SupportsMinimize(false);
    const TWeakPtr<SWindow> weakWindow = window;
    const TWeakPtr<SHandposeTimelineWidget> weakOwner = SharedThis(this);
    const TSharedRef<STextBlock> actorText = SNew(STextBlock)
        .Text_Lambda([draft]()
        {
            const AActor* actor = Cast<AActor>(draft->displayActor.ResolveObject());
            return actor
                ? FText::FromString(actor->GetActorLabel())
                : LOCTEXT("NoActor", "No Media Plate selected");
        });

    window->SetContent(
        SNew(SBorder).Padding(12.0f)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SCheckBox)
                .IsChecked(draft->enabled ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([draft](ECheckBoxState state)
                {
                    draft->enabled = state == ECheckBoxState::Checked;
                })
                [SNew(STextBlock).Text(LOCTEXT("Enable", "Enable Video Data"))]
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f)
            [
                SNew(SCheckBox)
                .IsChecked(draft->useToucanConfiguration ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .OnCheckStateChanged_Lambda([draft](ECheckBoxState state)
                {
                    draft->useToucanConfiguration = state == ECheckBoxState::Checked;
                })
                [SNew(STextBlock).Text(LOCTEXT("UseToucan", "Use ToucanSessionSequencer configuration"))]
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
                    [
                        SNew(SButton)
                        .Text(LOCTEXT("SelectDisplay", "Use Selected Actor"))
                        .ToolTipText(LOCTEXT("MediaPlateTip", "Select a Media Plate actor in the level viewport."))
                        .OnClicked_Lambda([draft]()
                        {
                            AActor* actor = GEditor ? GEditor->GetSelectedActors()->GetTop<AActor>() : nullptr;
                            if (actor && actor->FindComponentByClass<UMediaPlateComponent>())
                            {
                                draft->displayActor = FSoftObjectPath(actor);
                            }
                            return FReply::Handled();
                        })
                    ]
                    + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
                    [actorText]
                ]
                + SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
                    [
                        SNew(SButton)
                        .Text(LOCTEXT("ChooseFolder", "Load From Folder"))
                        .IsEnabled_Lambda([draft]() { return !draft->useToucanConfiguration; })
                        .OnClicked_Lambda([draft]()
                        {
                            if (IDesktopPlatform* desktop = FDesktopPlatformModule::Get())
                            {
                                FString folder;
                                if (desktop->OpenDirectoryDialog(
                                    FSlateApplication::Get().FindBestParentWindowHandleForDialogs(nullptr),
                                    TEXT("Choose a video folder"),
                                    draft->folder.IsEmpty() ? FPaths::ProjectDir() : draft->folder,
                                    folder))
                                {
                                    draft->folder = MoveTemp(folder);
                                }
                            }
                            return FReply::Handled();
                        })
                    ]
                    + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                        .MinDesiredWidth(360.0f)
                        .WrapTextAt(360.0f)
                        .Text_Lambda([draft]()
                        {
                            const FString folder = draft->getFolder();
                            return folder.IsEmpty()
                                ? LOCTEXT("NoFolder", "No video folder configured")
                                : FText::FromString(folder);
                        })
                    ]
                ]
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(0.0f, 8.0f, 0.0f, 0.0f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 6.0f, 0.0f)
                [
                    SNew(SButton).Text(LOCTEXT("Cancel", "Cancel"))
                    .OnClicked_Lambda([weakWindow]()
                    {
                        if (const TSharedPtr<SWindow> dialog = weakWindow.Pin())
                        {
                            dialog->RequestDestroyWindow();
                        }
                        return FReply::Handled();
                    })
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SButton).Text(LOCTEXT("Apply", "Apply"))
                    .OnClicked_Lambda([weakOwner, weakWindow, draft]()
                    {
                        if (const TSharedPtr<SHandposeTimelineWidget> owner = weakOwner.Pin())
                        {
                            owner->videoSettings = *draft;
                            owner->videoSettings.save();
                            owner->loadVideoForAnimation();
                        }
                        if (const TSharedPtr<SWindow> dialog = weakWindow.Pin())
                        {
                            dialog->RequestDestroyWindow();
                        }
                        return FReply::Handled();
                    })
                ]
            ]
        ]);
    videoSettingsWindow = window;
    FSlateApplication::Get().AddWindow(window);
    return FReply::Handled();
}

TSharedRef<SWidget> SHandposeTimelineWidget::makeVideoDataControls()
{
    return SNew(SHorizontalBox)
        .Visibility_Lambda([this]()
        {
            return videoSettings.enabled ? EVisibility::Visible : EVisibility::Collapsed;
        })
        + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
        [
            SNew(SButton)
            .IsEnabled_Lambda([this]() { return videoPreview.isReady(); })
            .Text_Lambda([this]()
            {
                return videoPreview.isPlaying()
                    ? LOCTEXT("Pause", "Pause Video") : LOCTEXT("Play", "Play Video");
            })
            .OnClicked_Lambda([this]()
            {
                videoPreview.togglePlaying();
                return FReply::Handled();
            })
        ]
        + SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
        [
            SNew(SSlider)
            .IsEnabled_Lambda([this]() { return videoPreview.isReady(); })
            .Value_Lambda([this]() { return videoPreview.getPositionFraction(); })
            .OnValueChanged_Lambda([this](float value) { videoPreview.seekFraction(value); })
            .ToolTipText(LOCTEXT("FullVideo", "Scrub the full video, including frames after the animation ends."))
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f)
        [
            SNew(SCheckBox)
            .IsEnabled_Lambda([this]() { return videoPreview.isReady(); })
            .IsChecked_Lambda([this]()
            {
                return videoPreview.isFollowing() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
            })
            .OnCheckStateChanged_Lambda([this](ECheckBoxState state)
            {
                videoPreview.setFollowing(state == ECheckBoxState::Checked);
            })
            [SNew(STextBlock).Text(LOCTEXT("Follow", "Follow Timeline"))]
        ]
        + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
        [
            SNew(STextBlock)
            .Text_Lambda([this]() { return videoPreview.getStatus(); })
        ];
}

void SHandposeTimelineWidget::loadVideoForAnimation()
{
    const UAnimSequenceBase* animation = loadedAnimation.Get();
    UWorld* world = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    videoPreview.load(animation ? animation->GetName() : FString(), world, videoSettings);
}

#undef LOCTEXT_NAMESPACE
