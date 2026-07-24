#include "AXiMorphTargetSelection.h"

#include "Animation/DebugSkelMeshComponent.h"
#include "Animation/MorphTarget.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/UObjectIterator.h"

namespace AXiSKMbsEditor::Private
{
static void GetSelection(const UDebugSkelMeshComponent& Component, TArray<FName>& OutNames)
{
	OutNames.Reset();

	for (const UMorphTarget* MorphTarget : Component.MorphTargetOfInterests)
	{
		if (MorphTarget)
		{
			OutNames.AddUnique(MorphTarget->GetFName());
		}
	}
}
}

bool AXiSKMbsEditor::GetSelectedMorphTargetNames(USkeletalMesh* SkeletalMesh, TArray<FName>& OutNames)
{
	OutNames.Reset();
	if (!SkeletalMesh)
	{
		return false;
	}

	TArray<FName> CandidateNames;
	for (TObjectIterator<UDebugSkelMeshComponent> It; It; ++It)
	{
		UDebugSkelMeshComponent* Component = *It;
		if (!IsValid(Component) || Component->IsTemplate() || Component->GetSkeletalMeshAsset() != SkeletalMesh)
		{
			continue;
		}

		Private::GetSelection(*Component, CandidateNames);
		if (CandidateNames.Num() > OutNames.Num())
		{
			OutNames = CandidateNames;
		}
	}

	return !OutNames.IsEmpty();
}

bool AXiSKMbsEditor::GetMostRecentlyActiveMorphTargetSelection(
	USkeletalMesh*& OutSkeletalMesh,
	TArray<FName>& OutNames)
{
	OutSkeletalMesh = nullptr;
	OutNames.Reset();

	UAssetEditorSubsystem* AssetEditorSubsystem = GEditor
		? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()
		: nullptr;
	double LatestActivationTime = -DBL_MAX;

	TArray<FName> CandidateNames;
	for (TObjectIterator<UDebugSkelMeshComponent> It; It; ++It)
	{
		UDebugSkelMeshComponent* Component = *It;
		if (!IsValid(Component) || Component->IsTemplate())
		{
			continue;
		}

		USkeletalMesh* SkeletalMesh = Component->GetSkeletalMeshAsset();
		if (!SkeletalMesh)
		{
			continue;
		}

		Private::GetSelection(*Component, CandidateNames);
		if (CandidateNames.IsEmpty())
		{
			continue;
		}

		double ActivationTime = 0.0;
		if (AssetEditorSubsystem)
		{
			if (IAssetEditorInstance* Editor = AssetEditorSubsystem->FindEditorForAsset(SkeletalMesh, false))
			{
				ActivationTime = Editor->GetLastActivationTime();
			}
		}

		if (!OutSkeletalMesh || ActivationTime > LatestActivationTime)
		{
			LatestActivationTime = ActivationTime;
			OutSkeletalMesh = SkeletalMesh;
			OutNames = CandidateNames;
		}
	}

	return OutSkeletalMesh != nullptr && !OutNames.IsEmpty();
}
