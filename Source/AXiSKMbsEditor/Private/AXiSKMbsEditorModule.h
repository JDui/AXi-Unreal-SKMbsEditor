#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class IInputProcessor;
class SSKMorphTargetRenameWindow;
class USkeletalMesh;

class FAXiSKMbsEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	void OpenMorphTargetEditorWindow();
	void OpenMorphTargetEditorWindowWithSelection(USkeletalMesh* InMesh, const TArray<FName>& InSelectedMorphTargetNames);
	bool TryAddMorphTargetContextMenuEntry();
	TSharedRef<class SDockTab> SpawnMorphTargetEditorTab(const class FSpawnTabArgs& Args);

	TSharedPtr<IInputProcessor> MorphTargetContextMenuInputProcessor;
	TWeakPtr<SSKMorphTargetRenameWindow> MorphTargetEditorWidget;
	TWeakObjectPtr<USkeletalMesh> PendingMesh;
	TArray<FName> PendingSelectedMorphTargetNames;
};
