#include "Widgets/SHandshapePickerWidget.h"

#include "AssetThumbnail.h"
#include "Framework/Application/SlateApplication.h"
#include "HandshapeCandidate.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SHandshapeTileWidget.h"
#include "Widgets/SHandposeFingerSelectionWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STileView.h"

#define LOCTEXT_NAMESPACE "SHandshapePickerWidget"

void SHandshapePickerWidget::Construct(const FArguments& arguments)
{
    segmentIndex = arguments._SegmentIndex;
    segment = arguments._Segment;
    emptyMessage = arguments._EmptyMessage;
    onHandshapeChosen = arguments._OnHandshapeChosen;
    thumbnailPool = MakeShared<FAssetThumbnailPool>(64);

    for (const FHandshapeCandidate& candidate : arguments._Candidates)
    {
        allCandidates.Add(MakeShared<FHandshapeCandidate>(candidate));
    }
    filterCandidates();

    ChildSlot
    [
        SNew(SBorder)
        .BorderImage(FAppStyle::GetBrush(TEXT("ToolPanel.GroupBorder")))
        .Padding(12.0f)
        .IsEnabled(segment.isValid())
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot()
            .AutoHeight()
            [
                SNew(STextBlock)
                .Text(segmentIndex != INDEX_NONE
                    ? FText::Format(
                        LOCTEXT("EditingSegment", "Editing Segment {0} · Frames {1}-{2}"),
                        FText::AsNumber(segmentIndex + 1),
                        FText::AsNumber(segment.startFrame),
                        FText::AsNumber(segment.endFrame))
                    : FText::Format(
                        LOCTEXT("EditingRange", "Editing Frames {0}-{1}"),
                        FText::AsNumber(segment.startFrame),
                        FText::AsNumber(segment.endFrame)))
                .Font(FAppStyle::GetFontStyle(TEXT("HeadingExtraSmall")))
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.0f, 10.0f)
            [
                SNew(SSearchBox)
                .HintText(LOCTEXT("SearchHint", "Search handshapes"))
                .OnTextChanged(this, &SHandshapePickerWidget::onSearchTextChanged)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.0f, 0.0f, 0.0f, 10.0f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot()
                .AutoHeight()
                [
                    SNew(SCheckBox)
                    .ToolTipText(LOCTEXT(
                        "PickSelectedFingersTooltip",
                        "After choosing a handshape, choose which fingers should keep their original animation."))
                    .OnCheckStateChanged(
                        this,
                        &SHandshapePickerWidget::onPickSelectedFingersChanged)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT("PickSelectedFingers", "Pick Selected Fingers"))
                    ]
                ]
                + SVerticalBox::Slot()
                .AutoHeight()
                .Padding(0.0f, 4.0f, 0.0f, 0.0f)
                [
                    SNew(SCheckBox)
                    .ToolTipText(LOCTEXT(
                        "AlsoPasteForOtherHandTooltip",
                        "Assign the selected handshape to the opposite-hand lane over the same frames."))
                    .OnCheckStateChanged(
                        this,
                        &SHandshapePickerWidget::onAlsoPasteForOtherHandChanged)
                    [
                        SNew(STextBlock)
                        .Text(LOCTEXT(
                            "AlsoPasteForOtherHand",
                            "Also Paste for Other Hand"))
                    ]
                ]
            ]
            + SVerticalBox::Slot()
            .FillHeight(1.0f)
            [
                SNew(SOverlay)
                + SOverlay::Slot()
                [
                    SAssignNew(tileView, STileView<FCandidateItem>)
                    .ListItemsSource(&filteredCandidates)
                    .OnGenerateTile(this, &SHandshapePickerWidget::onGenerateTile)
                    .OnSelectionChanged(this, &SHandshapePickerWidget::onSelectionChanged)
                    .ItemWidth(160.0f)
                    .ItemHeight(194.0f)
                    .SelectionMode(ESelectionMode::Single)
                ]
                + SOverlay::Slot()
                .HAlign(HAlign_Center)
                .VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                    .Visibility(this, &SHandshapePickerWidget::getEmptyStateVisibility)
                    .Text_Lambda(
                        [this]()
                        {
                            return FText::FromString(
                                emptyMessage.IsEmpty()
                                    ? TEXT("No handshapes match the search.")
                                    : emptyMessage);
                        })
                    .ColorAndOpacity(FSlateColor::UseSubduedForeground())
                ]
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.0f, 10.0f, 0.0f, 0.0f)
            [
                SNew(SSeparator)
            ]
            + SVerticalBox::Slot()
            .AutoHeight()
            .Padding(0.0f, 10.0f)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot()
                .FillWidth(1.0f)
                [
                    SNew(SVerticalBox)
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(STextBlock)
                        .Text(this, &SHandshapePickerWidget::getSelectedNameText)
                    ]
                    + SVerticalBox::Slot()
                    .AutoHeight()
                    [
                        SNew(STextBlock)
                        .Text(this, &SHandshapePickerWidget::getSelectedRelevanceText)
                        .ColorAndOpacity(FSlateColor::UseSubduedForeground())
                    ]
                ]
                + SHorizontalBox::Slot()
                .AutoWidth()
                .VAlign(VAlign_Bottom)
                [
                    SNew(SUniformGridPanel)
                    .SlotPadding(FMargin(4.0f, 0.0f))
                    + SUniformGridPanel::Slot(0, 0)
                    [
                        SNew(SButton)
                        .Text(LOCTEXT("Cancel", "Cancel"))
                        .OnClicked(this, &SHandshapePickerWidget::onCancelClicked)
                    ]
                    + SUniformGridPanel::Slot(1, 0)
                    [
                        SNew(SButton)
                        .Text(LOCTEXT("UseHandshape", "Use Handshape"))
                        .IsEnabled(this, &SHandshapePickerWidget::canUseHandshape)
                        .OnClicked(this, &SHandshapePickerWidget::onUseHandshapeClicked)
                    ]
                ]
            ]
        ]
    ];

    if (!segment.selectedHandshapeId.IsNone())
    {
        const FCandidateItem* existingSelection = allCandidates.FindByPredicate(
            [this](const FCandidateItem& candidate)
            {
                return candidate.IsValid() &&
                    candidate->handshapeId == segment.selectedHandshapeId;
            });
        if (existingSelection != nullptr)
        {
            selectedCandidate = *existingSelection;
            tileView->SetSelection(selectedCandidate);
        }
    }
}

void SHandshapePickerWidget::setOwnerWindow(const TSharedRef<SWindow>& window)
{
    ownerWindow = window;
}

void SHandshapePickerWidget::onSearchTextChanged(const FText& newSearchText)
{
    searchText = newSearchText.ToString();
    emptyMessage.Reset();
    filterCandidates();
    tileView->RequestListRefresh();
}

TSharedRef<ITableRow> SHandshapePickerWidget::onGenerateTile(
    FCandidateItem item,
    const TSharedRef<STableViewBase>& ownerTable)
{
    return SNew(STableRow<FCandidateItem>, ownerTable)
        .Padding(4.0f)
        [
            SNew(SHandshapeTileWidget)
            .Candidate(item)
            .ThumbnailPool(thumbnailPool)
        ];
}

void SHandshapePickerWidget::onSelectionChanged(
    FCandidateItem item,
    ESelectInfo::Type selectInfo)
{
    selectedCandidate = item;
}

FReply SHandshapePickerWidget::onCancelClicked()
{
    if (const TSharedPtr<SWindow> window = ownerWindow.Pin())
    {
        window->RequestDestroyWindow();
    }
    return FReply::Handled();
}

FReply SHandshapePickerWidget::onUseHandshapeClicked()
{
    if (!selectedCandidate.IsValid())
    {
        return FReply::Handled();
    }
    if (pickSelectedFingers)
    {
        openFingerSelectionWindow();
        return FReply::Handled();
    }
    submitSelectedHandshape({});
    return FReply::Handled();
}

void SHandshapePickerWidget::onPickSelectedFingersChanged(
    const ECheckBoxState state)
{
    pickSelectedFingers = state == ECheckBoxState::Checked;
}

void SHandshapePickerWidget::onAlsoPasteForOtherHandChanged(
    const ECheckBoxState state)
{
    alsoPasteForOtherHand = state == ECheckBoxState::Checked;
}

void SHandshapePickerWidget::openFingerSelectionWindow()
{
    const TSharedPtr<SWindow> pickerWindow = ownerWindow.Pin();
    if (!pickerWindow.IsValid())
    {
        return;
    }

    const TSharedRef<SWindow> fingerWindow = SNew(SWindow)
        .Title(LOCTEXT("SkipFingersTitle", "Skip Fingers"))
        .ClientSize(FVector2D(390.0f, 300.0f))
        .SupportsMaximize(false)
        .SupportsMinimize(false);
    const TSharedRef<SHandposeFingerSelectionWidget> fingerWidget =
        SNew(SHandposeFingerSelectionWidget)
        .OnSkippedFingersChosen(
            this,
            &SHandshapePickerWidget::onSkippedFingersChosen);
    fingerWidget->setOwnerWindow(fingerWindow);
    fingerWindow->SetContent(fingerWidget);
    FSlateApplication::Get().AddWindowAsNativeChild(fingerWindow, pickerWindow.ToSharedRef());
}

void SHandshapePickerWidget::onSkippedFingersChosen(
    const TArray<EHandposeFinger>& skippedFingers)
{
    submitSelectedHandshape(skippedFingers);
}

void SHandshapePickerWidget::submitSelectedHandshape(
    const TArray<EHandposeFinger>& skippedFingers)
{
    if (selectedCandidate.IsValid())
    {
        FHandshapeCandidate candidate = *selectedCandidate;
        candidate.skippedFingers = skippedFingers;
        onHandshapeChosen.ExecuteIfBound(
            segmentIndex,
            candidate,
            alsoPasteForOtherHand);
    }
    if (const TSharedPtr<SWindow> window = ownerWindow.Pin())
    {
        window->RequestDestroyWindow();
    }
}

FText SHandshapePickerWidget::getSelectedNameText() const
{
    return selectedCandidate.IsValid()
        ? selectedCandidate->displayName
        : LOCTEXT("NothingSelected", "No handshape selected");
}

FText SHandshapePickerWidget::getSelectedRelevanceText() const
{
    return selectedCandidate.IsValid()
        ? FText::Format(
            LOCTEXT("SelectedRelevance", "Relevance: {0}%"),
            FText::AsNumber(selectedCandidate->getRelevancePercent()))
        : FText::GetEmpty();
}

EVisibility SHandshapePickerWidget::getEmptyStateVisibility() const
{
    return filteredCandidates.IsEmpty()
        ? EVisibility::Visible
        : EVisibility::Collapsed;
}

bool SHandshapePickerWidget::canUseHandshape() const
{
    return selectedCandidate.IsValid();
}

void SHandshapePickerWidget::filterCandidates()
{
    filteredCandidates.Reset();
    for (const FCandidateItem& candidate : allCandidates)
    {
        if (candidate.IsValid() && candidate->matchesSearch(searchText))
        {
            filteredCandidates.Add(candidate);
        }
    }
}

#undef LOCTEXT_NAMESPACE
