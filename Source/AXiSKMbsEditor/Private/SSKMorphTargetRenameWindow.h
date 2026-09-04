#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STableRow.h"

class ITableRow;
class SHeaderRow;
class SListViewBase;
class STableViewBase;
class UMorphTarget;
class USkeletalMesh;

enum class EAXiMorphRenameMode : uint8
{
	RemoveLeadingCharacters,
	RemoveText,
	ReplaceText,
	AddPrefix,
	AddSuffix,
	InsertBeforeText,
	InsertAfterText,
	ComplexEdit
};

enum class EAXiMorphFilterMode : uint8
{
	Contains,
	DoesNotContain,
	Selected
};

enum class EAXiMorphComplexInsertPlacement : uint8
{
	BeforeText,
	AfterText
};

enum class EAXiMorphPreviewAction : uint8
{
	Unchanged,
	Rename,
	Merge,
	Error
};

struct FAXiMorphRenamePreviewRow
{
	TWeakObjectPtr<UMorphTarget> MorphTarget;
	FName OriginalName;
	FName DesiredName;
	EAXiMorphPreviewAction Action = EAXiMorphPreviewAction::Unchanged;
	FText Detail;
	bool bPrimaryInGroup = true;
};

class SAXiMorphPreviewRow final : public SMultiColumnTableRow<TSharedPtr<FAXiMorphRenamePreviewRow>>
{
public:
	SLATE_BEGIN_ARGS(SAXiMorphPreviewRow) {}
		SLATE_ARGUMENT(TSharedPtr<FAXiMorphRenamePreviewRow>, RowData)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& OwnerTableView);
	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& ColumnName) override;

private:
	FText GetActionText() const;
	FSlateColor GetActionColor() const;

	TSharedPtr<FAXiMorphRenamePreviewRow> RowData;
};

class SSKMorphTargetRenameWindow final : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSKMorphTargetRenameWindow) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void ConfigureSelectedMorphTargets(USkeletalMesh* InMesh, const TArray<FName>& InSelectedMorphTargetNames);

private:
	using FPreviewRowPtr = TSharedPtr<FAXiMorphRenamePreviewRow>;

	TSharedRef<SWidget> BuildMeshPicker();
	TSharedRef<SWidget> BuildRuleControls();
	TSharedRef<SWidget> BuildPreviewList();

	void OnMeshSelected(const FAssetData& AssetData);
	void InvalidatePreview();
	FReply OnPreviewOrApplyClicked();
	FReply OnSyncMorphCurvesToSkeletonClicked();
	void BuildPreview();
	void ApplyPreview();

	FString ApplyRuleToName(const FString& SourceName, FText& OutDetail) const;
	bool AreRuleInputsValid() const;
	bool HasBlockingPreviewError() const;
	bool HasAnyPreviewChange() const;
	int32 CountPreviewMerges() const;

	TSharedRef<ITableRow> OnGeneratePreviewRow(FPreviewRowPtr Row, const TSharedRef<STableViewBase>& OwnerTable);

	FText GetOperationLabel() const;
	FText GetPrimaryButtonText() const;
	FText GetStatusText() const;
	bool IsPrimaryButtonEnabled() const;
	EVisibility GetLeadingCountVisibility() const;
	EVisibility GetSearchTextVisibility() const;
	EVisibility GetAddTextVisibility() const;
	EVisibility GetComplexEditVisibility() const;
	EVisibility GetComplexFilterTextVisibility() const;

	void SetOperation(EAXiMorphRenameMode InMode);
	void SetLeadingCharacters(int32 InValue);
	TOptional<int32> GetLeadingCharacters() const;
	void SetSearchText(const FText& InText);
	FText GetSearchText() const;
	void SetAddText(const FText& InText);
	FText GetAddText() const;
	FText GetComplexFilterModeText() const;
	FText GetComplexInsertPlacementText() const;
	void SetComplexFilterText(const FText& InText);
	FText GetComplexFilterText() const;
	void SetComplexDeleteText(const FText& InText);
	FText GetComplexDeleteText() const;
	void SetComplexDeleteLeadingCharacters(int32 InValue);
	TOptional<int32> GetComplexDeleteLeadingCharacters() const;
	void SetComplexDeleteTrailingCharacters(int32 InValue);
	TOptional<int32> GetComplexDeleteTrailingCharacters() const;
	void SetComplexAddPrefixText(const FText& InText);
	FText GetComplexAddPrefixText() const;
	void SetComplexAddSuffixText(const FText& InText);
	FText GetComplexAddSuffixText() const;
	void SetComplexInsertAnchorText(const FText& InText);
	FText GetComplexInsertAnchorText() const;
	void SetComplexInsertText(const FText& InText);
	FText GetComplexInsertText() const;
	void SetComplexReplaceSearchText(const FText& InText);
	FText GetComplexReplaceSearchText() const;
	void SetComplexReplaceWithText(const FText& InText);
	FText GetComplexReplaceWithText() const;
	void SelectComplexFilterMode(EAXiMorphFilterMode InMode);
	void RefreshSelectedMorphTargetNames();

	static FText GetModeText(EAXiMorphRenameMode InMode);
	static FString MakeTemporaryMorphName(const FString& Prefix);

	void MergeMorphTargetData(USkeletalMesh& Mesh, UMorphTarget& Target, const TArray<UMorphTarget*>& Sources) const;
	void RewriteMeshDescriptionMorphTargets(USkeletalMesh& Mesh, const TMap<FName, TArray<FPreviewRowPtr>>& Groups) const;
	void UpdateImportedSourceFilenames(USkeletalMesh& Mesh, const TMap<FName, TArray<FPreviewRowPtr>>& Groups) const;

	TWeakObjectPtr<USkeletalMesh> SelectedMesh;
	EAXiMorphRenameMode CurrentMode = EAXiMorphRenameMode::RemoveLeadingCharacters;
	int32 LeadingCharacters = 0;
	FString SearchText;
	FString AddText;
	EAXiMorphFilterMode ComplexFilterMode = EAXiMorphFilterMode::Contains;
	FString ComplexFilterText;
	TSet<FName> SelectedMorphTargetNames;
	FString ComplexDeleteText;
	int32 ComplexDeleteLeadingCharacters = 0;
	int32 ComplexDeleteTrailingCharacters = 0;
	FString ComplexAddPrefixText;
	FString ComplexAddSuffixText;
	FString ComplexInsertAnchorText;
	FString ComplexInsertText;
	EAXiMorphComplexInsertPlacement ComplexInsertPlacement = EAXiMorphComplexInsertPlacement::AfterText;
	FString ComplexReplaceSearchText;
	FString ComplexReplaceWithText;

	bool bPreviewValid = false;
	FText StatusText;

	TArray<FPreviewRowPtr> PreviewRows;
	TSharedPtr<SListView<FPreviewRowPtr>> PreviewListView;
};
