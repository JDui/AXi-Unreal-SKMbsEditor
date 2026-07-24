#include "AXiSKMbsEditorModule.h"

#include "AXiMorphTargetSelection.h"
#include "SSKMorphTargetRenameWindow.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/MultiBox/MultiBox.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "InputCoreTypes.h"
#include "Layout/WidgetPath.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/SWindow.h"

#define LOCTEXT_NAMESPACE "FAXiSKMbsEditorModule"

namespace AXiSKMbsEditor
{
static const FName MorphTargetEditorTabName(TEXT("AXiSKMbsEditor_MorphTargetEditor"));
static const FName MorphTargetViewerWidgetType(TEXT("SMorphTargetViewer"));
static const FName MorphTargetMenuSection(TEXT("MorphTargetAction"));
static const FName MorphTargetMenuEntryHook(TEXT("AXiSKMbsEditor_MorphTargetAction"));

DECLARE_DELEGATE_RetVal(bool, FTryExtendMorphTargetContextMenu);

class FMorphTargetContextMenuInputProcessor final : public IInputProcessor
{
public:
	explicit FMorphTargetContextMenuInputProcessor(FTryExtendMorphTargetContextMenu InTryExtendMenu)
		: TryExtendMenu(MoveTemp(InTryExtendMenu))
	{
	}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		if (!bPendingExtension)
		{
			return;
		}

		if (TryExtendMenu.Execute() || --RemainingAttempts <= 0)
		{
			bPendingExtension = false;
		}
	}

	virtual bool HandleMouseButtonUpEvent(
		FSlateApplication& SlateApp,
		const FPointerEvent& MouseEvent) override
	{
		if (MouseEvent.GetEffectingButton() != EKeys::RightMouseButton)
		{
			return false;
		}

		const FWidgetPath WidgetPath = SlateApp.LocateWindowUnderMouse(
			MouseEvent.GetScreenSpacePosition(),
			SlateApp.GetInteractiveTopLevelWindows());

		for (int32 WidgetIndex = 0; WidgetIndex < WidgetPath.Widgets.Num(); ++WidgetIndex)
		{
			if (WidgetPath.Widgets[WidgetIndex].Widget->GetType() == MorphTargetViewerWidgetType)
			{
				bPendingExtension = true;
				RemainingAttempts = 5;
				break;
			}
		}

		return false;
	}

	virtual const TCHAR* GetDebugName() const override
	{
		return TEXT("AXiMorphTargetContextMenu");
	}

private:
	FTryExtendMorphTargetContextMenu TryExtendMenu;
	bool bPendingExtension = false;
	int32 RemainingAttempts = 0;
};

static TSharedPtr<SMultiBoxWidget> FindMultiBoxWidget(const TSharedRef<SWidget>& Widget)
{
	if (Widget->GetType() == TEXT("SMultiBoxWidget"))
	{
		return StaticCastSharedRef<SMultiBoxWidget>(Widget);
	}

	FChildren* Children = Widget->GetChildren();
	for (int32 ChildIndex = 0; Children && ChildIndex < Children->Num(); ++ChildIndex)
	{
		if (TSharedPtr<SMultiBoxWidget> Result = FindMultiBoxWidget(Children->GetChildAt(ChildIndex)))
		{
			return Result;
		}
	}

	return nullptr;
}
}

void FAXiSKMbsEditorModule::StartupModule()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		AXiSKMbsEditor::MorphTargetEditorTabName,
		FOnSpawnTab::CreateRaw(this, &FAXiSKMbsEditorModule::SpawnMorphTargetEditorTab))
		.SetDisplayName(LOCTEXT("MorphTargetEditorTabTitle", "AXi Morph Target Editor"))
		.SetTooltipText(LOCTEXT("MorphTargetEditorTooltip", "Batch rename and merge skeletal mesh morph targets."))
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.SkeletalMesh"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAXiSKMbsEditorModule::RegisterMenus));

	if (FSlateApplication::IsInitialized())
	{
		MorphTargetContextMenuInputProcessor = MakeShared<AXiSKMbsEditor::FMorphTargetContextMenuInputProcessor>(
			AXiSKMbsEditor::FTryExtendMorphTargetContextMenu::CreateRaw(
				this,
				&FAXiSKMbsEditorModule::TryAddMorphTargetContextMenuEntry));
		FSlateApplication::Get().RegisterInputPreProcessor(MorphTargetContextMenuInputProcessor);
	}
}

void FAXiSKMbsEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	if (FSlateApplication::IsInitialized() && MorphTargetContextMenuInputProcessor.IsValid())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(MorphTargetContextMenuInputProcessor);
		MorphTargetContextMenuInputProcessor.Reset();
	}

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(AXiSKMbsEditor::MorphTargetEditorTabName);
}

void FAXiSKMbsEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);
	UToolMenu* WindowMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
	FToolMenuSection& Section = WindowMenu->FindOrAddSection("WindowLayout");

	Section.AddMenuEntry(
		"AXiSKMbsEditor_OpenMorphTargetEditor",
		LOCTEXT("OpenMorphTargetEditorLabel", "AXi Morph Target Editor"),
		LOCTEXT("OpenMorphTargetEditorTooltip", "Open the morph target batch rename and merge window."),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.SkeletalMesh"),
		FUIAction(FExecuteAction::CreateRaw(this, &FAXiSKMbsEditorModule::OpenMorphTargetEditorWindow)));
}

void FAXiSKMbsEditorModule::OpenMorphTargetEditorWindow()
{
	FGlobalTabmanager::Get()->TryInvokeTab(AXiSKMbsEditor::MorphTargetEditorTabName);
}

void FAXiSKMbsEditorModule::OpenMorphTargetEditorWindowWithSelection(
	USkeletalMesh* InMesh,
	const TArray<FName>& InSelectedMorphTargetNames)
{
	if (!InMesh || InSelectedMorphTargetNames.IsEmpty())
	{
		return;
	}

	PendingMesh = InMesh;
	PendingSelectedMorphTargetNames = InSelectedMorphTargetNames;
	FGlobalTabmanager::Get()->TryInvokeTab(AXiSKMbsEditor::MorphTargetEditorTabName);

	if (TSharedPtr<SSKMorphTargetRenameWindow> EditorWidget = MorphTargetEditorWidget.Pin())
	{
		EditorWidget->ConfigureSelectedMorphTargets(InMesh, InSelectedMorphTargetNames);
		PendingMesh.Reset();
		PendingSelectedMorphTargetNames.Reset();
	}
}

bool FAXiSKMbsEditorModule::TryAddMorphTargetContextMenuEntry()
{
	if (!FSlateApplication::IsInitialized())
	{
		return false;
	}

	TSharedPtr<SWindow> MenuWindow = FSlateApplication::Get().GetVisibleMenuWindow();
	if (!MenuWindow.IsValid())
	{
		return false;
	}

	TSharedPtr<SMultiBoxWidget> MultiBoxWidget = AXiSKMbsEditor::FindMultiBoxWidget(MenuWindow.ToSharedRef());
	if (!MultiBoxWidget.IsValid())
	{
		return false;
	}

	TSharedRef<const FMultiBox> MultiBox = MultiBoxWidget->GetMultiBox();
	bool bIsMorphTargetMenu = false;
	for (const TSharedRef<const FMultiBlock>& Block : MultiBox->GetBlocks())
	{
		if (Block->GetExtensionHook() == AXiSKMbsEditor::MorphTargetMenuSection)
		{
			bIsMorphTargetMenu = true;
		}
		if (Block->GetExtensionHook() == AXiSKMbsEditor::MorphTargetMenuEntryHook)
		{
			return true;
		}
	}

	if (!bIsMorphTargetMenu)
	{
		return false;
	}

	USkeletalMesh* SkeletalMesh = nullptr;
	TArray<FName> SelectedMorphTargetNames;
	if (!AXiSKMbsEditor::GetMostRecentlyActiveMorphTargetSelection(SkeletalMesh, SelectedMorphTargetNames))
	{
		return false;
	}

	const TWeakObjectPtr<USkeletalMesh> WeakSkeletalMesh = SkeletalMesh;
	FMenuBuilder AdditionalEntries(true, nullptr);
	AdditionalEntries.AddMenuSeparator(AXiSKMbsEditor::MorphTargetMenuEntryHook);
	AdditionalEntries.AddMenuEntry(
		LOCTEXT("StartEditingSelectedMorphTargetsLabel", "AXi-开始编辑"),
		LOCTEXT("StartEditingSelectedMorphTargetsTooltip", "在 AXi Morph Target Editor 中编辑选中的 Morph Target。"),
		FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.SkeletalMesh"),
		FUIAction(FExecuteAction::CreateLambda(
			[this, WeakSkeletalMesh, SelectedMorphTargetNames]()
			{
				if (USkeletalMesh* Mesh = WeakSkeletalMesh.Get())
				{
					OpenMorphTargetEditorWindowWithSelection(Mesh, SelectedMorphTargetNames);
				}
			})),
		AXiSKMbsEditor::MorphTargetMenuEntryHook);

	TSharedRef<FMultiBox> MutableMultiBox = ConstCastSharedRef<FMultiBox>(MultiBox);
	for (const TSharedRef<const FMultiBlock>& Block : AdditionalEntries.GetMultiBox()->GetBlocks())
	{
		MutableMultiBox->AddMultiBlock(Block);
	}
	MultiBoxWidget->BuildMultiBoxWidget();
	return true;
}

TSharedRef<SDockTab> FAXiSKMbsEditorModule::SpawnMorphTargetEditorTab(const FSpawnTabArgs& Args)
{
	TSharedRef<SSKMorphTargetRenameWindow> EditorWidget = SNew(SSKMorphTargetRenameWindow);
	MorphTargetEditorWidget = EditorWidget;

	if (USkeletalMesh* Mesh = PendingMesh.Get())
	{
		EditorWidget->ConfigureSelectedMorphTargets(Mesh, PendingSelectedMorphTargetNames);
		PendingMesh.Reset();
		PendingSelectedMorphTargetNames.Reset();
	}

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			EditorWidget
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FAXiSKMbsEditorModule, AXiSKMbsEditor)
