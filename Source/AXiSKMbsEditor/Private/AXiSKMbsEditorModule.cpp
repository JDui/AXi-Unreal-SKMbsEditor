#include "AXiSKMbsEditorModule.h"

#include "SSKMorphTargetRenameWindow.h"
#include "Framework/Commands/UIAction.h"
#include "Framework/Docking/TabManager.h"
#include "Styling/AppStyle.h"
#include "ToolMenus.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "FAXiSKMbsEditorModule"

namespace AXiSKMbsEditor
{
static const FName MorphTargetEditorTabName(TEXT("AXiSKMbsEditor_MorphTargetEditor"));
}

void FAXiSKMbsEditorModule::StartupModule()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
		AXiSKMbsEditor::MorphTargetEditorTabName,
		FOnSpawnTab::CreateRaw(this, &FAXiSKMbsEditorModule::SpawnMorphTargetEditorTab))
		.SetDisplayName(LOCTEXT("MorphTargetEditorTabTitle", "AXi Morph Target Editor"))
		.SetTooltipText(LOCTEXT("MorphTargetEditorTooltip", "Batch rename and merge skeletal mesh morph targets."))
		.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "ClassIcon.SkeletalMesh"));

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FAXiSKMbsEditorModule::RegisterMenus));
}

void FAXiSKMbsEditorModule::ShutdownModule()
{
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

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

TSharedRef<SDockTab> FAXiSKMbsEditorModule::SpawnMorphTargetEditorTab(const FSpawnTabArgs& Args)
{
	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		[
			SNew(SSKMorphTargetRenameWindow)
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FAXiSKMbsEditorModule, AXiSKMbsEditor)
