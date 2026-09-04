#include "SSKMorphTargetRenameWindow.h"

#include "AXiMorphTargetSelection.h"
#include "Animation/AnimCurveMetaData.h"
#include "Animation/MorphTarget.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetData.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Framework/Notifications/NotificationManager.h"
#include "Framework/SlateDelegates.h"
#include "Misc/MessageDialog.h"
#include "Misc/ScopedSlowTask.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Rendering/SkeletalMeshModel.h"
#include "ScopedTransaction.h"
#include "SkeletalMeshAttributes.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SNumericEntryBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Notifications/SNotificationList.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/SListView.h"
#include "PropertyCustomizationHelpers.h"

#define LOCTEXT_NAMESPACE "SSKMorphTargetRenameWindow"

namespace AXiSKMbsEditor::Private
{
static const FName OriginalColumnName(TEXT("Original"));
static const FName DesiredColumnName(TEXT("Desired"));
static const FName ActionColumnName(TEXT("Action"));
static const FName DetailColumnName(TEXT("Detail"));

static const FLinearColor RenameColor(0.24f, 0.58f, 1.0f);
static const FLinearColor MergeColor(1.0f, 0.65f, 0.18f);
static const FLinearColor ErrorColor(1.0f, 0.16f, 0.12f);
static const FLinearColor UnchangedColor(0.7f, 0.7f, 0.7f);

static bool IsValidMorphObjectName(const FString& InName, FText& OutReason)
{
	if (InName.TrimStartAndEnd().IsEmpty())
	{
		OutReason = LOCTEXT("EmptyNameReason", "结果名称为空。");
		return false;
	}

	const FName CandidateName(*InName);
	return CandidateName.IsValidObjectName(OutReason);
}

static void CopyVertexMorphAttribute(
	FMeshDescription& MeshDescription,
	const FName SourceName,
	const FName TargetName)
{
	FSkeletalMeshAttributes Attributes(MeshDescription);
	const TVertexAttributesRef<FVector3f> SourcePositionDelta = Attributes.GetVertexMorphPositionDelta(SourceName);
	TVertexAttributesRef<FVector3f> TargetPositionDelta = Attributes.GetVertexMorphPositionDelta(TargetName);

	if (SourcePositionDelta.IsValid() && TargetPositionDelta.IsValid())
	{
		for (const FVertexID VertexID : MeshDescription.Vertices().GetElementIDs())
		{
			TargetPositionDelta[VertexID] = SourcePositionDelta[VertexID];
		}
	}

	const TVertexInstanceAttributesRef<FVector3f> SourceNormalDelta = Attributes.GetVertexInstanceMorphNormalDelta(SourceName);
	TVertexInstanceAttributesRef<FVector3f> TargetNormalDelta = Attributes.GetVertexInstanceMorphNormalDelta(TargetName);

	if (SourceNormalDelta.IsValid() && TargetNormalDelta.IsValid())
	{
		for (const FVertexInstanceID VertexInstanceID : MeshDescription.VertexInstances().GetElementIDs())
		{
			TargetNormalDelta[VertexInstanceID] = SourceNormalDelta[VertexInstanceID];
		}
	}
}

static void AddVertexMorphAttribute(
	FMeshDescription& MeshDescription,
	const FName SourceName,
	const FName TargetName,
	const bool bAddNormals)
{
	FSkeletalMeshAttributes Attributes(MeshDescription);
	const TVertexAttributesRef<FVector3f> SourcePositionDelta = Attributes.GetVertexMorphPositionDelta(SourceName);
	TVertexAttributesRef<FVector3f> TargetPositionDelta = Attributes.GetVertexMorphPositionDelta(TargetName);

	if (SourcePositionDelta.IsValid() && TargetPositionDelta.IsValid())
	{
		for (const FVertexID VertexID : MeshDescription.Vertices().GetElementIDs())
		{
			TargetPositionDelta[VertexID] += SourcePositionDelta[VertexID];
		}
	}

	if (!bAddNormals)
	{
		return;
	}

	const TVertexInstanceAttributesRef<FVector3f> SourceNormalDelta = Attributes.GetVertexInstanceMorphNormalDelta(SourceName);
	TVertexInstanceAttributesRef<FVector3f> TargetNormalDelta = Attributes.GetVertexInstanceMorphNormalDelta(TargetName);

	if (SourceNormalDelta.IsValid() && TargetNormalDelta.IsValid())
	{
		for (const FVertexInstanceID VertexInstanceID : MeshDescription.VertexInstances().GetElementIDs())
		{
			TargetNormalDelta[VertexInstanceID] += SourceNormalDelta[VertexInstanceID];
		}
	}
}

static bool MorphAttributeHasNormals(FMeshDescription& MeshDescription, const FName MorphName)
{
	FSkeletalMeshAttributes Attributes(MeshDescription);
	return Attributes.GetVertexInstanceMorphNormalDelta(MorphName).IsValid();
}

static FName MakeMorphAttributeName(const FName MorphName)
{
	return FName(*(TEXT("Morph-") + MorphName.ToString()));
}
}

using namespace AXiSKMbsEditor::Private;

void SAXiMorphPreviewRow::Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& OwnerTableView)
{
	RowData = InArgs._RowData;
	SMultiColumnTableRow<TSharedPtr<FAXiMorphRenamePreviewRow>>::Construct(
		FSuperRowType::FArguments()
		.Padding(FMargin(4.0f, 2.0f)),
		OwnerTableView);
}

TSharedRef<SWidget> SAXiMorphPreviewRow::GenerateWidgetForColumn(const FName& ColumnName)
{
	using namespace AXiSKMbsEditor::Private;

	FText CellText = FText::GetEmpty();
	FSlateColor CellColor = FSlateColor::UseForeground();

	if (RowData.IsValid())
	{
		if (ColumnName == OriginalColumnName)
		{
			CellText = FText::FromName(RowData->OriginalName);
		}
		else if (ColumnName == DesiredColumnName)
		{
			CellText = FText::FromName(RowData->DesiredName);
		}
		else if (ColumnName == ActionColumnName)
		{
			CellText = GetActionText();
			CellColor = GetActionColor();
		}
		else if (ColumnName == DetailColumnName)
		{
			CellText = RowData->Detail;
		}
	}

	return SNew(STextBlock)
		.Text(CellText)
		.ColorAndOpacity(CellColor)
		.OverflowPolicy(ETextOverflowPolicy::Ellipsis);
}

FText SAXiMorphPreviewRow::GetActionText() const
{
	if (!RowData.IsValid())
	{
		return FText::GetEmpty();
	}

	switch (RowData->Action)
	{
	case EAXiMorphPreviewAction::Rename:
		return LOCTEXT("PreviewActionRename", "改名");
	case EAXiMorphPreviewAction::Merge:
		return LOCTEXT("PreviewActionMerge", "合并");
	case EAXiMorphPreviewAction::Error:
		return LOCTEXT("PreviewActionError", "错误");
	case EAXiMorphPreviewAction::Unchanged:
	default:
		return LOCTEXT("PreviewActionUnchanged", "不变");
	}
}

FSlateColor SAXiMorphPreviewRow::GetActionColor() const
{
	using namespace AXiSKMbsEditor::Private;

	if (!RowData.IsValid())
	{
		return FSlateColor::UseForeground();
	}

	switch (RowData->Action)
	{
	case EAXiMorphPreviewAction::Rename:
		return RenameColor;
	case EAXiMorphPreviewAction::Merge:
		return MergeColor;
	case EAXiMorphPreviewAction::Error:
		return ErrorColor;
	case EAXiMorphPreviewAction::Unchanged:
	default:
		return UnchangedColor;
	}
}

void SSKMorphTargetRenameWindow::Construct(const FArguments& InArgs)
{
	StatusText = LOCTEXT("InitialStatus", "选择一个 Skeletal Mesh 后设置规则。");

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FAppStyle::GetBrush("Brushes.Panel"))
		.Padding(12.0f)
		[
			SNew(SVerticalBox)

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				BuildMeshPicker()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 10.0f, 0.0f, 8.0f)
			[
				SNew(SSeparator)
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				BuildRuleControls()
			]

			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.Padding(0.0f, 12.0f, 0.0f, 10.0f)
			[
				BuildPreviewList()
			]

			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)

				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(this, &SSKMorphTargetRenameWindow::GetStatusText)
					.ToolTipText(this, &SSKMorphTargetRenameWindow::GetStatusText)
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.Text(LOCTEXT("SyncMorphCurvesToSkeletonButton", "同步BS曲线到骨骼"))
					.ToolTipText(LOCTEXT("SyncMorphCurvesToSkeletonTooltip", "将当前 Skeletal Mesh 的所有 Morph Target 同步到其 Skeleton 曲线，并启用 Morph Target 标记。不受改名规则或选中项筛选影响；完成后请保存 Skeleton 资产。"))
					.IsEnabled_Lambda([this]() { return SelectedMesh.IsValid(); })
					.OnClicked(this, &SSKMorphTargetRenameWindow::OnSyncMorphCurvesToSkeletonClicked)
				]

				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(8.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.Text(this, &SSKMorphTargetRenameWindow::GetPrimaryButtonText)
					.IsEnabled(this, &SSKMorphTargetRenameWindow::IsPrimaryButtonEnabled)
					.OnClicked(this, &SSKMorphTargetRenameWindow::OnPreviewOrApplyClicked)
				]
			]
		]
	];
}

void SSKMorphTargetRenameWindow::ConfigureSelectedMorphTargets(
	USkeletalMesh* InMesh,
	const TArray<FName>& InSelectedMorphTargetNames)
{
	SelectedMesh = InMesh;
	SelectedMorphTargetNames = TSet<FName>(InSelectedMorphTargetNames);
	CurrentMode = EAXiMorphRenameMode::ComplexEdit;
	ComplexFilterMode = EAXiMorphFilterMode::Selected;
	StatusText = FText::Format(
		LOCTEXT("SelectedMorphTargetsConfiguredStatus", "已配置 {0} 个选中项。"),
		FText::AsNumber(SelectedMorphTargetNames.Num()));
	InvalidatePreview();
}

TSharedRef<SWidget> SSKMorphTargetRenameWindow::BuildMeshPicker()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.Text(LOCTEXT("MeshPickerLabel", "Skeletal Mesh"))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
		]

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 5.0f, 0.0f, 0.0f)
		[
			SNew(SObjectPropertyEntryBox)
			.AllowedClass(USkeletalMesh::StaticClass())
			.ObjectPath_Lambda([this]()
			{
				return SelectedMesh.IsValid() ? SelectedMesh->GetPathName() : FString();
			})
			.DisplayUseSelected(true)
			.DisplayBrowse(true)
			.DisplayThumbnail(true)
			.OnObjectChanged(this, &SSKMorphTargetRenameWindow::OnMeshSelected)
		];
}

TSharedRef<SWidget> SSKMorphTargetRenameWindow::BuildRuleControls()
{
	return SNew(SGridPanel)
		.FillColumn(1, 1.0f)

		+ SGridPanel::Slot(0, 0)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("OperationLabel", "Operation"))
		]

		+ SGridPanel::Slot(1, 0)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SComboButton)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &SSKMorphTargetRenameWindow::GetOperationLabel)
			]
			.MenuContent()
			[
				SNew(SVerticalBox)

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::RemoveLeadingCharacters))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::RemoveLeadingCharacters);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::RemoveText))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::RemoveText);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::ReplaceText))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::ReplaceText);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::AddPrefix))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::AddPrefix);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::AddSuffix))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::AddSuffix);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::InsertBeforeText))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::InsertBeforeText);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::InsertAfterText))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::InsertAfterText);
						return FReply::Handled();
					})
				]

				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(GetModeText(EAXiMorphRenameMode::ComplexEdit))
					.OnClicked_Lambda([this]()
					{
						SetOperation(EAXiMorphRenameMode::ComplexEdit);
						return FReply::Handled();
					})
				]
			]
		]

		+ SGridPanel::Slot(0, 1)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("LeadingCharactersLabel", "Count"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetLeadingCountVisibility)
		]

		+ SGridPanel::Slot(1, 1)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SNumericEntryBox<int32>)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetLeadingCountVisibility)
			.MinValue(0)
			.MinSliderValue(0)
			.Value(this, &SSKMorphTargetRenameWindow::GetLeadingCharacters)
			.OnValueChanged(this, &SSKMorphTargetRenameWindow::SetLeadingCharacters)
		]

		+ SGridPanel::Slot(0, 2)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("SearchTextLabel", "Find"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetSearchTextVisibility)
		]

		+ SGridPanel::Slot(1, 2)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetSearchTextVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetSearchText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetSearchText)
		]

		+ SGridPanel::Slot(0, 3)
		.Padding(0.0f, 0.0f, 8.0f, 0.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("AddTextLabel", "Text"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetAddTextVisibility)
		]

		+ SGridPanel::Slot(1, 3)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetAddTextVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetAddText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetAddText)
		]

		+ SGridPanel::Slot(0, 4)
		.Padding(0.0f, 10.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexFilterHeader", "筛选"))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(0, 5)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexFilterModeLabel", "条件"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 5)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SComboButton)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &SSKMorphTargetRenameWindow::GetComplexFilterModeText)
			]
			.MenuContent()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(LOCTEXT("ComplexFilterContains", "包含指定文本"))
					.OnClicked_Lambda([this]()
					{
						SelectComplexFilterMode(EAXiMorphFilterMode::Contains);
						return FReply::Handled();
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(LOCTEXT("ComplexFilterDoesNotContain", "不包含指定文本"))
					.OnClicked_Lambda([this]()
					{
						SelectComplexFilterMode(EAXiMorphFilterMode::DoesNotContain);
						return FReply::Handled();
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(LOCTEXT("ComplexFilterSelected", "选中项"))
					.OnClicked_Lambda([this]()
					{
						SelectComplexFilterMode(EAXiMorphFilterMode::Selected);
						return FReply::Handled();
					})
				]
			]
		]

		+ SGridPanel::Slot(0, 6)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexFilterTextLabel", "文本"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexFilterTextVisibility)
		]

		+ SGridPanel::Slot(1, 6)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexFilterTextVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexFilterText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexFilterText)
		]

		+ SGridPanel::Slot(0, 7)
		.Padding(0.0f, 8.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexDeleteHeader", "删除"))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(0, 8)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexDeleteTextLabel", "指定文本"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 8)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexDeleteText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexDeleteText)
		]

		+ SGridPanel::Slot(0, 9)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexDeleteLeadingLabel", "前几位"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 9)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SNumericEntryBox<int32>)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.MinValue(0)
			.MinSliderValue(0)
			.Value(this, &SSKMorphTargetRenameWindow::GetComplexDeleteLeadingCharacters)
			.OnValueChanged(this, &SSKMorphTargetRenameWindow::SetComplexDeleteLeadingCharacters)
		]

		+ SGridPanel::Slot(0, 10)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexDeleteTrailingLabel", "后几位"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 10)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SNumericEntryBox<int32>)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.MinValue(0)
			.MinSliderValue(0)
			.Value(this, &SSKMorphTargetRenameWindow::GetComplexDeleteTrailingCharacters)
			.OnValueChanged(this, &SSKMorphTargetRenameWindow::SetComplexDeleteTrailingCharacters)
		]

		+ SGridPanel::Slot(0, 11)
		.Padding(0.0f, 8.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexAddHeader", "添加"))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(0, 12)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexAddPrefixLabel", "前缀"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 12)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexAddPrefixText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexAddPrefixText)
		]

		+ SGridPanel::Slot(0, 13)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexAddSuffixLabel", "后缀"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 13)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexAddSuffixText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexAddSuffixText)
		]

		+ SGridPanel::Slot(0, 14)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexInsertAnchorLabel", "定位文本"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 14)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexInsertAnchorText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexInsertAnchorText)
		]

		+ SGridPanel::Slot(0, 15)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexInsertTextLabel", "追加文本"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 15)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexInsertText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexInsertText)
		]

		+ SGridPanel::Slot(0, 16)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexInsertPlacementLabel", "位置"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 16)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SComboButton)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.ButtonContent()
			[
				SNew(STextBlock)
				.Text(this, &SSKMorphTargetRenameWindow::GetComplexInsertPlacementText)
			]
			.MenuContent()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(LOCTEXT("ComplexInsertBefore", "在定位文本前"))
					.OnClicked_Lambda([this]()
					{
						ComplexInsertPlacement = EAXiMorphComplexInsertPlacement::BeforeText;
						StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
						InvalidatePreview();
						return FReply::Handled();
					})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SButton)
					.Text(LOCTEXT("ComplexInsertAfter", "在定位文本后"))
					.OnClicked_Lambda([this]()
					{
						ComplexInsertPlacement = EAXiMorphComplexInsertPlacement::AfterText;
						StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
						InvalidatePreview();
						return FReply::Handled();
					})
				]
			]
		]

		+ SGridPanel::Slot(0, 17)
		.Padding(0.0f, 8.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexReplaceHeader", "替换文本"))
			.Font(FAppStyle::GetFontStyle("NormalFontBold"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(0, 18)
		.Padding(0.0f, 0.0f, 8.0f, 6.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexReplaceFindLabel", "查找"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 18)
		.Padding(0.0f, 0.0f, 0.0f, 6.0f)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexReplaceSearchText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexReplaceSearchText)
		]

		+ SGridPanel::Slot(0, 19)
		.Padding(0.0f, 0.0f, 8.0f, 0.0f)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ComplexReplaceWithLabel", "替换为"))
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
		]

		+ SGridPanel::Slot(1, 19)
		[
			SNew(SEditableTextBox)
			.Visibility(this, &SSKMorphTargetRenameWindow::GetComplexEditVisibility)
			.Text(this, &SSKMorphTargetRenameWindow::GetComplexReplaceWithText)
			.OnTextChanged(this, &SSKMorphTargetRenameWindow::SetComplexReplaceWithText)
		];
}

TSharedRef<SWidget> SSKMorphTargetRenameWindow::BuildPreviewList()
{
	using namespace AXiSKMbsEditor::Private;

	return SAssignNew(PreviewListView, SListView<FPreviewRowPtr>)
		.ListItemsSource(&PreviewRows)
		.SelectionMode(ESelectionMode::None)
		.OnGenerateRow(this, &SSKMorphTargetRenameWindow::OnGeneratePreviewRow)
		.HeaderRow
		(
			SNew(SHeaderRow)
			+ SHeaderRow::Column(OriginalColumnName)
			.DefaultLabel(LOCTEXT("OriginalColumn", "Original"))
			.FillWidth(0.28f)

			+ SHeaderRow::Column(DesiredColumnName)
			.DefaultLabel(LOCTEXT("DesiredColumn", "Preview"))
			.FillWidth(0.28f)

			+ SHeaderRow::Column(ActionColumnName)
			.DefaultLabel(LOCTEXT("ActionColumn", "Action"))
			.FixedWidth(90.0f)

			+ SHeaderRow::Column(DetailColumnName)
			.DefaultLabel(LOCTEXT("DetailColumn", "Detail"))
			.FillWidth(0.36f)
		);
}

void SSKMorphTargetRenameWindow::OnMeshSelected(const FAssetData& AssetData)
{
	USkeletalMesh* PreviousMesh = SelectedMesh.Get();
	SelectedMesh = Cast<USkeletalMesh>(AssetData.GetAsset());
	if (SelectedMesh.Get() != PreviousMesh)
	{
		SelectedMorphTargetNames.Reset();
	}
	InvalidatePreview();

	if (USkeletalMesh* Mesh = SelectedMesh.Get())
	{
		StatusText = FText::Format(
			LOCTEXT("MeshSelectedStatus", "{0} selected. {1} morph targets."),
			FText::FromString(Mesh->GetName()),
			FText::AsNumber(Mesh->GetMorphTargets().Num()));
	}
	else
	{
		StatusText = LOCTEXT("MeshClearedStatus", "选择一个 Skeletal Mesh 后设置规则。");
	}
}

void SSKMorphTargetRenameWindow::InvalidatePreview()
{
	bPreviewValid = false;
	PreviewRows.Reset();

	if (PreviewListView.IsValid())
	{
		PreviewListView->RequestListRefresh();
	}
}

FReply SSKMorphTargetRenameWindow::OnPreviewOrApplyClicked()
{
	if (!bPreviewValid)
	{
		BuildPreview();
	}
	else
	{
		ApplyPreview();
	}

	return FReply::Handled();
}

FReply SSKMorphTargetRenameWindow::OnSyncMorphCurvesToSkeletonClicked()
{
	USkeletalMesh* Mesh = SelectedMesh.Get();
	if (!Mesh)
	{
		StatusText = LOCTEXT("NoMeshSyncStatus", "请选择一个 Skeletal Mesh。");
		return FReply::Handled();
	}

	USkeleton* Skeleton = Mesh->GetSkeleton();
	if (!Skeleton)
	{
		StatusText = LOCTEXT("NoSkeletonSyncStatus", "当前 Skeletal Mesh 未关联 Skeleton，无法同步曲线。");
		return FReply::Handled();
	}

	TSet<FName> MorphNames;
	TArray<FName> CurvesToAdd;
	TArray<FName> CurvesToFlag;
	for (const UMorphTarget* MorphTarget : Mesh->GetMorphTargets())
	{
		if (!MorphTarget || MorphNames.Contains(MorphTarget->GetFName()))
		{
			continue;
		}

		const FName MorphName = MorphTarget->GetFName();
		MorphNames.Add(MorphName);
		const FCurveMetaData* ExistingCurveMetaData = Skeleton->GetCurveMetaData(MorphName);
		if (!ExistingCurveMetaData)
		{
			CurvesToAdd.Add(MorphName);
		}
		else if (!ExistingCurveMetaData->Type.bMorphtarget)
		{
			CurvesToFlag.Add(MorphName);
		}
	}

	if (MorphNames.IsEmpty())
	{
		StatusText = LOCTEXT("NoMorphTargetsSyncStatus", "当前 Skeletal Mesh 没有 Morph Target，无需同步。");
		return FReply::Handled();
	}

	if (CurvesToAdd.IsEmpty() && CurvesToFlag.IsEmpty())
	{
		StatusText = FText::Format(
			LOCTEXT("MorphCurvesAlreadySyncedStatus", "{0} 个 BS 曲线已全部同步到 Skeleton「{1}」，无需修改。"),
			FText::AsNumber(MorphNames.Num()), FText::FromString(Skeleton->GetName()));
		return FReply::Handled();
	}

	{
		const FScopedTransaction Transaction(LOCTEXT("SyncMorphCurvesTransaction", "同步BS曲线到骨骼"));
		// The skeleton owns the metadata object, which may be created by the first addition.
		Skeleton->Modify();
		for (const FName CurveName : CurvesToAdd)
		{
			Skeleton->AddCurveMetaData(CurveName, false);
		}

		// Use the metadata setter shared by UE 5.5 and 5.8 for undo and change notifications.
		// It preserves existing material flags, linked bones, and LOD settings.
		UAnimCurveMetaData* MorphCurveMetaData = Skeleton->GetAssetUserData<UAnimCurveMetaData>();
		check(MorphCurveMetaData);
		for (const FName CurveName : CurvesToAdd)
		{
			MorphCurveMetaData->SetCurveMetaDataMorphTarget(CurveName, true);
		}
		for (const FName CurveName : CurvesToFlag)
		{
			MorphCurveMetaData->SetCurveMetaDataMorphTarget(CurveName, true);
		}
		Skeleton->MarkPackageDirty();
	}

	StatusText = FText::Format(
		LOCTEXT("MorphCurvesSyncedStatus", "已同步到 Skeleton「{0}」：新增 {1} 条曲线，补齐 {2} 条 Morph Target 标记，已有 {3} 条。请保存 Skeleton 资产。"),
		FText::FromString(Skeleton->GetName()),
		FText::AsNumber(CurvesToAdd.Num()),
		FText::AsNumber(CurvesToFlag.Num()),
		FText::AsNumber(MorphNames.Num() - CurvesToAdd.Num() - CurvesToFlag.Num()));
	FNotificationInfo Info(StatusText);
	Info.ExpireDuration = 6.0f;
	FSlateNotificationManager::Get().AddNotification(Info);
	return FReply::Handled();
}

void SSKMorphTargetRenameWindow::BuildPreview()
{
	PreviewRows.Reset();

	USkeletalMesh* Mesh = SelectedMesh.Get();
	if (!Mesh)
	{
		StatusText = LOCTEXT("NoMeshPreviewStatus", "请选择一个 Skeletal Mesh。");
		InvalidatePreview();
		return;
	}

	if (!AreRuleInputsValid())
	{
		StatusText = LOCTEXT("InvalidRuleStatus", "规则输入不完整。");
		InvalidatePreview();
		return;
	}

	if (CurrentMode == EAXiMorphRenameMode::ComplexEdit &&
		ComplexFilterMode == EAXiMorphFilterMode::Selected)
	{
		RefreshSelectedMorphTargetNames();
	}

	const TArray<TObjectPtr<UMorphTarget>>& MorphTargets = Mesh->GetMorphTargets();
	if (MorphTargets.IsEmpty())
	{
		StatusText = LOCTEXT("NoMorphTargetsStatus", "当前 Skeletal Mesh 没有 Morph Target。");
		InvalidatePreview();
		return;
	}

	TMap<FName, TArray<int32>> RowsByDesiredName;

	for (UMorphTarget* MorphTarget : MorphTargets)
	{
		if (!MorphTarget)
		{
			continue;
		}

		FText RuleDetail;
		const FString OriginalName = MorphTarget->GetFName().ToString();
		const FString DesiredNameString = ApplyRuleToName(OriginalName, RuleDetail);

		const FPreviewRowPtr Row = MakeShared<FAXiMorphRenamePreviewRow>();
		Row->MorphTarget = MorphTarget;
		Row->OriginalName = MorphTarget->GetFName();
		Row->DesiredName = FName(*DesiredNameString);
		Row->Detail = RuleDetail;

		FText InvalidReason;
		if (!IsValidMorphObjectName(DesiredNameString, InvalidReason))
		{
			Row->Action = EAXiMorphPreviewAction::Error;
			Row->Detail = InvalidReason;
		}
		else
		{
			RowsByDesiredName.FindOrAdd(Row->DesiredName).Add(PreviewRows.Num());
		}

		PreviewRows.Add(Row);
	}

	for (const TPair<FName, TArray<int32>>& Pair : RowsByDesiredName)
	{
		const TArray<int32>& GroupRows = Pair.Value;
		int32 PrimaryRowIndex = GroupRows[0];

		for (const int32 RowIndex : GroupRows)
		{
			if (PreviewRows[RowIndex]->OriginalName == Pair.Key)
			{
				PrimaryRowIndex = RowIndex;
				break;
			}
		}

		for (const int32 RowIndex : GroupRows)
		{
			FAXiMorphRenamePreviewRow& Row = *PreviewRows[RowIndex];
			Row.bPrimaryInGroup = RowIndex == PrimaryRowIndex;

			if (GroupRows.Num() > 1 && RowIndex != PrimaryRowIndex)
			{
				Row.Action = EAXiMorphPreviewAction::Merge;
				Row.Detail = FText::Format(LOCTEXT("MergeDetail", "合并到 {0}。"), FText::FromName(Pair.Key));
			}
			else if (Row.OriginalName == Row.DesiredName)
			{
				Row.Action = EAXiMorphPreviewAction::Unchanged;
				if (Row.Detail.IsEmpty())
				{
					Row.Detail = LOCTEXT("UnchangedDetail", "名称保持不变。");
				}
			}
			else
			{
				Row.Action = EAXiMorphPreviewAction::Rename;
				Row.Detail = LOCTEXT("RenameDetail", "将保留数据并改名。");
			}
		}
	}

	bPreviewValid = true;

	if (PreviewListView.IsValid())
	{
		PreviewListView->RequestListRefresh();
	}

	const int32 MergeCount = CountPreviewMerges();
	if (HasBlockingPreviewError())
	{
		StatusText = LOCTEXT("PreviewHasErrorsStatus", "预览中有无效名称，修正后才能应用。");
	}
	else if (!HasAnyPreviewChange())
	{
		StatusText = LOCTEXT("PreviewNoChangesStatus", "预览完成，没有需要应用的变化。");
	}
	else if (MergeCount > 0)
	{
		StatusText = FText::Format(
			LOCTEXT("PreviewWithMergesStatus", "预览完成：{0} 个目标会合并。点击应用时会再次确认。"),
			FText::AsNumber(MergeCount));
	}
	else
	{
		StatusText = LOCTEXT("PreviewReadyStatus", "预览完成，可以应用。");
	}
}

void SSKMorphTargetRenameWindow::ApplyPreview()
{
	USkeletalMesh* Mesh = SelectedMesh.Get();
	if (!Mesh)
	{
		StatusText = LOCTEXT("NoMeshApplyStatus", "请选择一个 Skeletal Mesh。");
		return;
	}

	if (!bPreviewValid)
	{
		BuildPreview();
	}

	if (HasBlockingPreviewError())
	{
		FMessageDialog::Open(EAppMsgType::Ok, LOCTEXT("CannotApplyErrors", "预览中存在无效名称，无法应用。"));
		return;
	}

	if (!HasAnyPreviewChange())
	{
		StatusText = LOCTEXT("NoChangesApplyStatus", "没有需要应用的变化。");
		return;
	}

	const int32 MergeCount = CountPreviewMerges();
	if (MergeCount > 0)
	{
		const EAppReturnType::Type ConfirmResult = FMessageDialog::Open(
			EAppMsgType::YesNo,
			FText::Format(
				LOCTEXT("ConfirmMergeMessage", "将有 {0} 个 Morph Target 被合并到同名目标中。合并会把相同 LOD、相同 SourceIdx 的 delta 叠加，并移除被合并的目标。是否继续？"),
				FText::AsNumber(MergeCount)));

		if (ConfirmResult != EAppReturnType::Yes)
		{
			StatusText = LOCTEXT("MergeCancelledStatus", "应用已取消。");
			return;
		}
	}

	TMap<FName, TArray<FPreviewRowPtr>> Groups;
	for (const FPreviewRowPtr& Row : PreviewRows)
	{
		if (!Row.IsValid() || Row->Action == EAXiMorphPreviewAction::Error || !Row->MorphTarget.IsValid())
		{
			continue;
		}

		Groups.FindOrAdd(Row->DesiredName).Add(Row);
	}

	FScopedSlowTask SlowTask(3.0f, LOCTEXT("ApplyingSlowTask", "Applying morph target rename rules..."));
	SlowTask.MakeDialogDelayed(0.5f);

	const FScopedTransaction Transaction(LOCTEXT("ApplyTransaction", "Apply Morph Target Rename Rules"));

	SlowTask.EnterProgressFrame(1.0f, LOCTEXT("PreparingMorphTargets", "Preparing morph targets..."));

	Mesh->Modify();
	Mesh->PreEditChange(nullptr);

	for (const FPreviewRowPtr& Row : PreviewRows)
	{
		if (Row.IsValid() && Row->MorphTarget.IsValid())
		{
			Row->MorphTarget->Modify();
		}
	}

	TSet<UMorphTarget*> TemporarilyRenamedTargets;
	for (const TPair<FName, TArray<FPreviewRowPtr>>& Pair : Groups)
	{
		UMorphTarget* PrimaryTarget = nullptr;
		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			UMorphTarget* MorphTarget = Row->MorphTarget.Get();
			if (!MorphTarget)
			{
				continue;
			}

			if (!PrimaryTarget || MorphTarget->GetFName() == Pair.Key)
			{
				PrimaryTarget = MorphTarget;
				if (MorphTarget->GetFName() == Pair.Key)
				{
					break;
				}
			}
		}

		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			UMorphTarget* MorphTarget = Row->MorphTarget.Get();
			if (!MorphTarget)
			{
				continue;
			}

			if (MorphTarget != PrimaryTarget || MorphTarget->GetFName() != Pair.Key)
			{
				const FString TemporaryName = MakeTemporaryMorphName(MorphTarget->GetName());
				MorphTarget->Rename(*TemporaryName, nullptr, REN_DontCreateRedirectors);
				TemporarilyRenamedTargets.Add(MorphTarget);
			}
		}
	}

	SlowTask.EnterProgressFrame(1.0f, LOCTEXT("MergingMorphTargets", "Merging morph target data..."));

	for (const TPair<FName, TArray<FPreviewRowPtr>>& Pair : Groups)
	{
		UMorphTarget* PrimaryTarget = nullptr;
		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			UMorphTarget* MorphTarget = Row->MorphTarget.Get();
			if (!MorphTarget)
			{
				continue;
			}

			if (!PrimaryTarget || Row->OriginalName == Pair.Key)
			{
				PrimaryTarget = MorphTarget;
				if (Row->OriginalName == Pair.Key)
				{
					break;
				}
			}
		}

		if (!PrimaryTarget)
		{
			continue;
		}

		if (PrimaryTarget->GetFName() != Pair.Key)
		{
			PrimaryTarget->Rename(*Pair.Key.ToString(), nullptr, REN_DontCreateRedirectors);
		}

		TArray<UMorphTarget*> SourcesToMerge;
		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			UMorphTarget* MorphTarget = Row->MorphTarget.Get();
			if (MorphTarget && MorphTarget != PrimaryTarget)
			{
				SourcesToMerge.Add(MorphTarget);
			}
		}

		if (!SourcesToMerge.IsEmpty())
		{
			MergeMorphTargetData(*Mesh, *PrimaryTarget, SourcesToMerge);

			for (UMorphTarget* Source : SourcesToMerge)
			{
				Mesh->UnregisterMorphTarget(Source, false);
				Source->ClearFlags(RF_Standalone);
				Source->Rename(*MakeTemporaryMorphName(Source->GetName()), GetTransientPackage(), REN_DontCreateRedirectors);
			}
		}
	}

	SlowTask.EnterProgressFrame(1.0f, LOCTEXT("FinalizingMorphTargets", "Finalizing skeletal mesh..."));

	RewriteMeshDescriptionMorphTargets(*Mesh, Groups);
	UpdateImportedSourceFilenames(*Mesh, Groups);
	Mesh->InitMorphTargetsAndRebuildRenderData();
	Mesh->MarkPackageDirty();

	InvalidatePreview();
	StatusText = LOCTEXT("ApplyCompleteStatus", "应用完成。");

	FNotificationInfo Info(LOCTEXT("ApplyCompleteNotification", "Morph Target rename rules applied."));
	Info.ExpireDuration = 3.0f;
	FSlateNotificationManager::Get().AddNotification(Info);
}

FString SSKMorphTargetRenameWindow::ApplyRuleToName(const FString& SourceName, FText& OutDetail) const
{
	switch (CurrentMode)
	{
	case EAXiMorphRenameMode::RemoveLeadingCharacters:
	{
		const int32 ChopCount = FMath::Clamp(LeadingCharacters, 0, SourceName.Len());
		if (ChopCount == 0)
		{
			OutDetail = LOCTEXT("RemoveZeroDetail", "删除 0 个字符，名称保持不变。");
			return SourceName;
		}
		return SourceName.RightChop(ChopCount);
	}
	case EAXiMorphRenameMode::RemoveText:
	{
		const FString Result = SourceName.Replace(*SearchText, TEXT(""));
		if (Result == SourceName)
		{
			OutDetail = LOCTEXT("RemoveTextNotFoundDetail", "未找到文本，名称保持不变。");
		}
		return Result;
	}
	case EAXiMorphRenameMode::ReplaceText:
	{
		const FString Result = SourceName.Replace(*SearchText, *AddText);
		if (Result == SourceName)
		{
			OutDetail = LOCTEXT("ReplaceTextNotFoundDetail", "未找到查找文本，名称保持不变。");
		}
		return Result;
	}
	case EAXiMorphRenameMode::AddPrefix:
		return AddText + SourceName;
	case EAXiMorphRenameMode::AddSuffix:
		return SourceName + AddText;
	case EAXiMorphRenameMode::InsertBeforeText:
	{
		const int32 FoundIndex = SourceName.Find(SearchText);
		if (FoundIndex == INDEX_NONE)
		{
			OutDetail = LOCTEXT("InsertBeforeNotFoundDetail", "未找到定位文本，名称保持不变。");
			return SourceName;
		}
		return SourceName.Left(FoundIndex) + AddText + SourceName.Mid(FoundIndex);
	}
	case EAXiMorphRenameMode::InsertAfterText:
	{
		const int32 FoundIndex = SourceName.Find(SearchText);
		if (FoundIndex == INDEX_NONE)
		{
			OutDetail = LOCTEXT("InsertAfterNotFoundDetail", "未找到定位文本，名称保持不变。");
			return SourceName;
		}
		const int32 InsertIndex = FoundIndex + SearchText.Len();
		return SourceName.Left(InsertIndex) + AddText + SourceName.Mid(InsertIndex);
	}
	case EAXiMorphRenameMode::ComplexEdit:
	{
		if (ComplexFilterMode == EAXiMorphFilterMode::Selected)
		{
			if (!SelectedMorphTargetNames.Contains(FName(*SourceName)))
			{
				OutDetail = LOCTEXT("ComplexSelectedFilterSkippedDetail", "不在选中项中，跳过。");
				return SourceName;
			}
		}
		else if (!ComplexFilterText.IsEmpty())
		{
			const bool bContainsFilterText = SourceName.Contains(ComplexFilterText);
			const bool bPassesFilter = ComplexFilterMode == EAXiMorphFilterMode::Contains ? bContainsFilterText : !bContainsFilterText;
			if (!bPassesFilter)
			{
				OutDetail = LOCTEXT("ComplexFilterSkippedDetail", "未匹配筛选条件，跳过。");
				return SourceName;
			}
		}

		FString Result = SourceName;
		TArray<FString> AppliedSteps;

		if (!ComplexDeleteText.IsEmpty())
		{
			const FString BeforeDelete = Result;
			Result = Result.Replace(*ComplexDeleteText, TEXT(""));
			if (Result != BeforeDelete)
			{
				AppliedSteps.Add(TEXT("删除指定文本"));
			}
		}

		const int32 LeadingDeleteCount = FMath::Clamp(ComplexDeleteLeadingCharacters, 0, Result.Len());
		if (LeadingDeleteCount > 0)
		{
			Result = Result.RightChop(LeadingDeleteCount);
			AppliedSteps.Add(TEXT("删除前几位"));
		}

		const int32 TrailingDeleteCount = FMath::Clamp(ComplexDeleteTrailingCharacters, 0, Result.Len());
		if (TrailingDeleteCount > 0)
		{
			Result.LeftChopInline(TrailingDeleteCount);
			AppliedSteps.Add(TEXT("删除后几位"));
		}

		if (!ComplexAddPrefixText.IsEmpty())
		{
			Result = ComplexAddPrefixText + Result;
			AppliedSteps.Add(TEXT("添加前缀"));
		}

		if (!ComplexAddSuffixText.IsEmpty())
		{
			Result += ComplexAddSuffixText;
			AppliedSteps.Add(TEXT("添加后缀"));
		}

		if (!ComplexInsertAnchorText.IsEmpty() && !ComplexInsertText.IsEmpty())
		{
			const int32 FoundIndex = Result.Find(ComplexInsertAnchorText);
			if (FoundIndex == INDEX_NONE)
			{
				AppliedSteps.Add(TEXT("定位文本未找到，跳过追加"));
			}
			else
			{
				const int32 InsertIndex = ComplexInsertPlacement == EAXiMorphComplexInsertPlacement::BeforeText
					? FoundIndex
					: FoundIndex + ComplexInsertAnchorText.Len();
				Result = Result.Left(InsertIndex) + ComplexInsertText + Result.Mid(InsertIndex);
				AppliedSteps.Add(TEXT("追加文本"));
			}
		}

		if (!ComplexReplaceSearchText.IsEmpty())
		{
			const FString BeforeReplace = Result;
			Result = Result.Replace(*ComplexReplaceSearchText, *ComplexReplaceWithText);
			if (Result != BeforeReplace)
			{
				AppliedSteps.Add(TEXT("替换文本"));
			}
		}

		if (!AppliedSteps.IsEmpty())
		{
			OutDetail = FText::FromString(FString::Join(AppliedSteps, TEXT(" / ")));
		}

		return Result;
	}
	default:
		return SourceName;
	}
}

bool SSKMorphTargetRenameWindow::AreRuleInputsValid() const
{
	switch (CurrentMode)
	{
	case EAXiMorphRenameMode::RemoveLeadingCharacters:
		return LeadingCharacters >= 0;
	case EAXiMorphRenameMode::RemoveText:
		return !SearchText.IsEmpty();
	case EAXiMorphRenameMode::ReplaceText:
		return !SearchText.IsEmpty();
	case EAXiMorphRenameMode::AddPrefix:
	case EAXiMorphRenameMode::AddSuffix:
		return !AddText.IsEmpty();
	case EAXiMorphRenameMode::InsertBeforeText:
	case EAXiMorphRenameMode::InsertAfterText:
		return !SearchText.IsEmpty() && !AddText.IsEmpty();
	case EAXiMorphRenameMode::ComplexEdit:
		return true;
	default:
		return false;
	}
}

bool SSKMorphTargetRenameWindow::HasBlockingPreviewError() const
{
	for (const FPreviewRowPtr& Row : PreviewRows)
	{
		if (Row.IsValid() && Row->Action == EAXiMorphPreviewAction::Error)
		{
			return true;
		}
	}

	return false;
}

bool SSKMorphTargetRenameWindow::HasAnyPreviewChange() const
{
	for (const FPreviewRowPtr& Row : PreviewRows)
	{
		if (Row.IsValid() &&
			(Row->Action == EAXiMorphPreviewAction::Rename || Row->Action == EAXiMorphPreviewAction::Merge))
		{
			return true;
		}
	}

	return false;
}

int32 SSKMorphTargetRenameWindow::CountPreviewMerges() const
{
	int32 MergeCount = 0;
	for (const FPreviewRowPtr& Row : PreviewRows)
	{
		if (Row.IsValid() && Row->Action == EAXiMorphPreviewAction::Merge)
		{
			++MergeCount;
		}
	}

	return MergeCount;
}

TSharedRef<ITableRow> SSKMorphTargetRenameWindow::OnGeneratePreviewRow(FPreviewRowPtr Row, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(SAXiMorphPreviewRow, OwnerTable)
		.RowData(Row);
}

FText SSKMorphTargetRenameWindow::GetOperationLabel() const
{
	return GetModeText(CurrentMode);
}

FText SSKMorphTargetRenameWindow::GetPrimaryButtonText() const
{
	return bPreviewValid ? LOCTEXT("ApplyButton", "应用") : LOCTEXT("PreviewButton", "预览");
}

FText SSKMorphTargetRenameWindow::GetStatusText() const
{
	return StatusText;
}

bool SSKMorphTargetRenameWindow::IsPrimaryButtonEnabled() const
{
	return SelectedMesh.IsValid() && AreRuleInputsValid();
}

EVisibility SSKMorphTargetRenameWindow::GetLeadingCountVisibility() const
{
	return CurrentMode == EAXiMorphRenameMode::RemoveLeadingCharacters ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SSKMorphTargetRenameWindow::GetSearchTextVisibility() const
{
	return CurrentMode == EAXiMorphRenameMode::RemoveText ||
		CurrentMode == EAXiMorphRenameMode::ReplaceText ||
		CurrentMode == EAXiMorphRenameMode::InsertBeforeText ||
		CurrentMode == EAXiMorphRenameMode::InsertAfterText
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

EVisibility SSKMorphTargetRenameWindow::GetAddTextVisibility() const
{
	return CurrentMode == EAXiMorphRenameMode::AddPrefix ||
		CurrentMode == EAXiMorphRenameMode::AddSuffix ||
		CurrentMode == EAXiMorphRenameMode::ReplaceText ||
		CurrentMode == EAXiMorphRenameMode::InsertBeforeText ||
		CurrentMode == EAXiMorphRenameMode::InsertAfterText
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

EVisibility SSKMorphTargetRenameWindow::GetComplexEditVisibility() const
{
	return CurrentMode == EAXiMorphRenameMode::ComplexEdit ? EVisibility::Visible : EVisibility::Collapsed;
}

EVisibility SSKMorphTargetRenameWindow::GetComplexFilterTextVisibility() const
{
	return CurrentMode == EAXiMorphRenameMode::ComplexEdit &&
		ComplexFilterMode != EAXiMorphFilterMode::Selected
		? EVisibility::Visible
		: EVisibility::Collapsed;
}

void SSKMorphTargetRenameWindow::SetOperation(EAXiMorphRenameMode InMode)
{
	CurrentMode = InMode;
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

void SSKMorphTargetRenameWindow::SetLeadingCharacters(const int32 InValue)
{
	LeadingCharacters = FMath::Max(0, InValue);
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

TOptional<int32> SSKMorphTargetRenameWindow::GetLeadingCharacters() const
{
	return LeadingCharacters;
}

void SSKMorphTargetRenameWindow::SetSearchText(const FText& InText)
{
	SearchText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetSearchText() const
{
	return FText::FromString(SearchText);
}

void SSKMorphTargetRenameWindow::SetAddText(const FText& InText)
{
	AddText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetAddText() const
{
	return FText::FromString(AddText);
}

FText SSKMorphTargetRenameWindow::GetComplexFilterModeText() const
{
	switch (ComplexFilterMode)
	{
	case EAXiMorphFilterMode::Contains:
		return LOCTEXT("ComplexFilterModeContainsText", "包含指定文本");
	case EAXiMorphFilterMode::DoesNotContain:
		return LOCTEXT("ComplexFilterModeDoesNotContainText", "不包含指定文本");
	case EAXiMorphFilterMode::Selected:
		return LOCTEXT("ComplexFilterModeSelectedText", "选中项");
	default:
		return FText::GetEmpty();
	}
}

FText SSKMorphTargetRenameWindow::GetComplexInsertPlacementText() const
{
	return ComplexInsertPlacement == EAXiMorphComplexInsertPlacement::BeforeText
		? LOCTEXT("ComplexInsertPlacementBeforeText", "在定位文本前")
		: LOCTEXT("ComplexInsertPlacementAfterText", "在定位文本后");
}

void SSKMorphTargetRenameWindow::SetComplexFilterText(const FText& InText)
{
	ComplexFilterText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexFilterText() const
{
	return FText::FromString(ComplexFilterText);
}

void SSKMorphTargetRenameWindow::SelectComplexFilterMode(const EAXiMorphFilterMode InMode)
{
	ComplexFilterMode = InMode;
	if (ComplexFilterMode == EAXiMorphFilterMode::Selected)
	{
		RefreshSelectedMorphTargetNames();
		StatusText = FText::Format(
			LOCTEXT("SelectedMorphTargetsRefreshedStatus", "已读取 {0} 个选中项，重新预览后再应用。"),
			FText::AsNumber(SelectedMorphTargetNames.Num()));
	}
	else
	{
		StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	}
	InvalidatePreview();
}

void SSKMorphTargetRenameWindow::RefreshSelectedMorphTargetNames()
{
	TArray<FName> SelectedNames;
	AXiSKMbsEditor::GetSelectedMorphTargetNames(SelectedMesh.Get(), SelectedNames);
	SelectedMorphTargetNames = TSet<FName>(SelectedNames);
}

void SSKMorphTargetRenameWindow::SetComplexDeleteText(const FText& InText)
{
	ComplexDeleteText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexDeleteText() const
{
	return FText::FromString(ComplexDeleteText);
}

void SSKMorphTargetRenameWindow::SetComplexDeleteLeadingCharacters(const int32 InValue)
{
	ComplexDeleteLeadingCharacters = FMath::Max(0, InValue);
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

TOptional<int32> SSKMorphTargetRenameWindow::GetComplexDeleteLeadingCharacters() const
{
	return ComplexDeleteLeadingCharacters;
}

void SSKMorphTargetRenameWindow::SetComplexDeleteTrailingCharacters(const int32 InValue)
{
	ComplexDeleteTrailingCharacters = FMath::Max(0, InValue);
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

TOptional<int32> SSKMorphTargetRenameWindow::GetComplexDeleteTrailingCharacters() const
{
	return ComplexDeleteTrailingCharacters;
}

void SSKMorphTargetRenameWindow::SetComplexAddPrefixText(const FText& InText)
{
	ComplexAddPrefixText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexAddPrefixText() const
{
	return FText::FromString(ComplexAddPrefixText);
}

void SSKMorphTargetRenameWindow::SetComplexAddSuffixText(const FText& InText)
{
	ComplexAddSuffixText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexAddSuffixText() const
{
	return FText::FromString(ComplexAddSuffixText);
}

void SSKMorphTargetRenameWindow::SetComplexInsertAnchorText(const FText& InText)
{
	ComplexInsertAnchorText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexInsertAnchorText() const
{
	return FText::FromString(ComplexInsertAnchorText);
}

void SSKMorphTargetRenameWindow::SetComplexInsertText(const FText& InText)
{
	ComplexInsertText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexInsertText() const
{
	return FText::FromString(ComplexInsertText);
}

void SSKMorphTargetRenameWindow::SetComplexReplaceSearchText(const FText& InText)
{
	ComplexReplaceSearchText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexReplaceSearchText() const
{
	return FText::FromString(ComplexReplaceSearchText);
}

void SSKMorphTargetRenameWindow::SetComplexReplaceWithText(const FText& InText)
{
	ComplexReplaceWithText = InText.ToString();
	StatusText = LOCTEXT("RuleChangedStatus", "规则已更改，重新预览后再应用。");
	InvalidatePreview();
}

FText SSKMorphTargetRenameWindow::GetComplexReplaceWithText() const
{
	return FText::FromString(ComplexReplaceWithText);
}

FText SSKMorphTargetRenameWindow::GetModeText(const EAXiMorphRenameMode InMode)
{
	switch (InMode)
	{
	case EAXiMorphRenameMode::RemoveLeadingCharacters:
		return LOCTEXT("ModeRemoveLeadingCharacters", "删除前 N 个字符");
	case EAXiMorphRenameMode::RemoveText:
		return LOCTEXT("ModeRemoveText", "删除指定文本");
	case EAXiMorphRenameMode::ReplaceText:
		return LOCTEXT("ModeReplaceText", "文本替换");
	case EAXiMorphRenameMode::AddPrefix:
		return LOCTEXT("ModeAddPrefix", "添加前缀");
	case EAXiMorphRenameMode::AddSuffix:
		return LOCTEXT("ModeAddSuffix", "添加后缀");
	case EAXiMorphRenameMode::InsertBeforeText:
		return LOCTEXT("ModeInsertBeforeText", "在指定文本前插入");
	case EAXiMorphRenameMode::InsertAfterText:
		return LOCTEXT("ModeInsertAfterText", "在指定文本后插入");
	case EAXiMorphRenameMode::ComplexEdit:
		return LOCTEXT("ModeComplexEdit", "复杂编辑模式");
	default:
		return LOCTEXT("ModeUnknown", "Unknown");
	}
}

FString SSKMorphTargetRenameWindow::MakeTemporaryMorphName(const FString& Prefix)
{
	return FString::Printf(
		TEXT("__AXiMbsTemp_%s_%s"),
		*Prefix.Left(32),
		*FGuid::NewGuid().ToString(EGuidFormats::Digits));
}

void SSKMorphTargetRenameWindow::MergeMorphTargetData(
	USkeletalMesh& Mesh,
	UMorphTarget& Target,
	const TArray<UMorphTarget*>& Sources) const
{
	FSkeletalMeshModel* ImportedModel = Mesh.GetImportedModel();
	if (!ImportedModel)
	{
		return;
	}

	TArray<UMorphTarget*> AllTargets;
	AllTargets.Add(&Target);
	AllTargets.Append(Sources);

	int32 MaxLODCount = 0;
	for (UMorphTarget* MorphTarget : AllTargets)
	{
		if (MorphTarget)
		{
			MaxLODCount = FMath::Max(MaxLODCount, MorphTarget->GetMorphLODModels().Num());
		}
	}

	struct FLODMergeData
	{
		TArray<FMorphTargetDelta> Deltas;
		int32 NumBaseMeshVerts = 0;
		bool bGeneratedByEngine = true;
		FString SourceFilename;
	};

	TArray<FLODMergeData> MergedLODData;
	MergedLODData.SetNum(MaxLODCount);

	for (int32 LODIndex = 0; LODIndex < MaxLODCount; ++LODIndex)
	{
		TMap<uint32, FMorphTargetDelta> DeltasBySourceIndex;
		FLODMergeData& MergeData = MergedLODData[LODIndex];

		for (UMorphTarget* MorphTarget : AllTargets)
		{
			if (!MorphTarget || !MorphTarget->GetMorphLODModels().IsValidIndex(LODIndex))
			{
				continue;
			}

			const FMorphTargetLODModel& LODModel = MorphTarget->GetMorphLODModels()[LODIndex];
			MergeData.NumBaseMeshVerts = FMath::Max(MergeData.NumBaseMeshVerts, LODModel.NumBaseMeshVerts);
			MergeData.bGeneratedByEngine = MergeData.bGeneratedByEngine && LODModel.bGeneratedByEngine;
			if (MergeData.SourceFilename.IsEmpty())
			{
				MergeData.SourceFilename = LODModel.SourceFilename;
			}

			for (const FMorphTargetDelta& Delta : LODModel.Vertices)
			{
				if (FMorphTargetDelta* ExistingDelta = DeltasBySourceIndex.Find(Delta.SourceIdx))
				{
					ExistingDelta->PositionDelta += Delta.PositionDelta;
					ExistingDelta->TangentZDelta += Delta.TangentZDelta;
				}
				else
				{
					DeltasBySourceIndex.Add(Delta.SourceIdx, Delta);
				}
			}
		}

		DeltasBySourceIndex.GenerateValueArray(MergeData.Deltas);
		MergeData.Deltas.Sort([](const FMorphTargetDelta& A, const FMorphTargetDelta& B)
		{
			return A.SourceIdx < B.SourceIdx;
		});
	}

	Target.EmptyMorphLODModels();

	for (int32 LODIndex = 0; LODIndex < MergedLODData.Num(); ++LODIndex)
	{
		if (!ImportedModel->LODModels.IsValidIndex(LODIndex) || MergedLODData[LODIndex].Deltas.IsEmpty())
		{
			continue;
		}

		const FSkeletalMeshLODModel& LODModel = ImportedModel->LODModels[LODIndex];
		Target.PopulateDeltas(MergedLODData[LODIndex].Deltas, LODIndex, LODModel.Sections, true, MergedLODData[LODIndex].bGeneratedByEngine);

		TArray<FMorphTargetLODModel>& TargetLODModels = Target.GetMorphLODModels();
		if (TargetLODModels.IsValidIndex(LODIndex))
		{
			TargetLODModels[LODIndex].NumBaseMeshVerts = MergedLODData[LODIndex].NumBaseMeshVerts;
			TargetLODModels[LODIndex].bGeneratedByEngine = MergedLODData[LODIndex].bGeneratedByEngine;
			TargetLODModels[LODIndex].SourceFilename = MergedLODData[LODIndex].SourceFilename;
		}
	}

	Target.RemoveEmptyMorphTargets();
}

void SSKMorphTargetRenameWindow::RewriteMeshDescriptionMorphTargets(
	USkeletalMesh& Mesh,
	const TMap<FName, TArray<FPreviewRowPtr>>& Groups) const
{
	constexpr int32 LODIndex = 0;
	if (!Mesh.HasMeshDescription(LODIndex))
	{
		Mesh.InvalidateDeriveDataCacheGUID();
		return;
	}

	FMeshDescription* MeshDescription = Mesh.GetMeshDescription(LODIndex);
	if (!MeshDescription)
	{
		Mesh.InvalidateDeriveDataCacheGUID();
		return;
	}

	Mesh.ModifyMeshDescription(LODIndex);

	FSkeletalMeshAttributes Attributes(*MeshDescription);
	const TArray<FName> ExistingMorphNames = Attributes.GetMorphTargetNames();
	TSet<FName> ExistingMorphNameSet(ExistingMorphNames);

	TMap<FName, FName> TempNameByOriginalName;
	for (const TPair<FName, TArray<FPreviewRowPtr>>& Pair : Groups)
	{
		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			if (!Row.IsValid() || !ExistingMorphNameSet.Contains(Row->OriginalName))
			{
				continue;
			}

			const FName TempName(*MakeTemporaryMorphName(Row->OriginalName.ToString()));
			const bool bHasNormals = MorphAttributeHasNormals(*MeshDescription, Row->OriginalName);
			if (Attributes.RegisterMorphTargetAttribute(TempName, bHasNormals))
			{
				CopyVertexMorphAttribute(*MeshDescription, Row->OriginalName, TempName);
				Attributes.UnregisterMorphTargetAttribute(Row->OriginalName);
				TempNameByOriginalName.Add(Row->OriginalName, TempName);
			}
		}
	}

	for (const TPair<FName, TArray<FPreviewRowPtr>>& Pair : Groups)
	{
		bool bHasAnySourceAttribute = false;
		bool bIncludeNormals = false;

		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			if (!Row.IsValid())
			{
				continue;
			}

			if (const FName* TempName = TempNameByOriginalName.Find(Row->OriginalName))
			{
				bHasAnySourceAttribute = true;
				bIncludeNormals = bIncludeNormals || MorphAttributeHasNormals(*MeshDescription, *TempName);
			}
		}

		if (!bHasAnySourceAttribute)
		{
			continue;
		}

		if (!Attributes.RegisterMorphTargetAttribute(Pair.Key, bIncludeNormals))
		{
			const FName AttributeName = MakeMorphAttributeName(Pair.Key);
			if (bIncludeNormals && !MeshDescription->VertexInstanceAttributes().HasAttribute(AttributeName))
			{
				MeshDescription->VertexInstanceAttributes().RegisterAttribute<FVector3f>(AttributeName, 1, FVector3f::ZeroVector, EMeshAttributeFlags::None);
			}
		}

		for (const FPreviewRowPtr& Row : Pair.Value)
		{
			if (!Row.IsValid())
			{
				continue;
			}

			if (const FName* TempName = TempNameByOriginalName.Find(Row->OriginalName))
			{
				AddVertexMorphAttribute(*MeshDescription, *TempName, Pair.Key, bIncludeNormals);
			}
		}
	}

	for (const TPair<FName, FName>& Pair : TempNameByOriginalName)
	{
		Attributes.UnregisterMorphTargetAttribute(Pair.Value);
	}

	Mesh.CommitMeshDescription(LODIndex);
}

void SSKMorphTargetRenameWindow::UpdateImportedSourceFilenames(
	USkeletalMesh& Mesh,
	const TMap<FName, TArray<FPreviewRowPtr>>& Groups) const
{
	for (int32 LODIndex = 0; LODIndex < Mesh.GetLODNum(); ++LODIndex)
	{
		FSkeletalMeshLODInfo* LODInfo = Mesh.GetLODInfo(LODIndex);
		if (!LODInfo)
		{
			continue;
		}

		for (const TPair<FName, TArray<FPreviewRowPtr>>& Pair : Groups)
		{
			for (const FPreviewRowPtr& Row : Pair.Value)
			{
				if (!Row.IsValid())
				{
					continue;
				}

				const FString OldNameString = Row->OriginalName.ToString();
				const FString NewNameString = Pair.Key.ToString();

				if (const FMorphTargetImportedSourceFileInfo* SourceFileInfo = LODInfo->ImportedMorphTargetSourceFilename.Find(OldNameString))
				{
					if (!LODInfo->ImportedMorphTargetSourceFilename.Contains(NewNameString))
					{
						LODInfo->ImportedMorphTargetSourceFilename.FindOrAdd(NewNameString).SetSourceFilename(SourceFileInfo->GetSourceFilename());
					}

					if (OldNameString != NewNameString)
					{
						LODInfo->ImportedMorphTargetSourceFilename.Remove(OldNameString);
					}
				}
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
