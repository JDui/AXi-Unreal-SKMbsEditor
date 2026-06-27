#pragma once

#include "Modules/ModuleManager.h"

class FAXiSKMbsEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void RegisterMenus();
	void OpenMorphTargetEditorWindow();
	TSharedRef<class SDockTab> SpawnMorphTargetEditorTab(const class FSpawnTabArgs& Args);
};
