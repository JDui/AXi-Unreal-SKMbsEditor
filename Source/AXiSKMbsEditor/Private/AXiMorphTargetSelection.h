#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;

namespace AXiSKMbsEditor
{
bool GetSelectedMorphTargetNames(USkeletalMesh* SkeletalMesh, TArray<FName>& OutNames);
bool GetMostRecentlyActiveMorphTargetSelection(USkeletalMesh*& OutSkeletalMesh, TArray<FName>& OutNames);
}
