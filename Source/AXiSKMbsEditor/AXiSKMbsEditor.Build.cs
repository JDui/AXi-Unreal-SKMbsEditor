using UnrealBuildTool;

public class AXiSKMbsEditor : ModuleRules
{
	public AXiSKMbsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new[]
			{
				"AppFramework",
				"InputCore",
				"LevelEditor",
				"MeshDescription",
				"PropertyEditor",
				"SkeletalMeshDescription",
				"ToolMenus",
				"UnrealEd"
			}
		);
	}
}
