using UnrealBuildTool;

public class SteelCircuit : ModuleRules
{
	public SteelCircuit(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"DeveloperSettings",
			"UMG",
			"Slate",
			"SlateCore",
			"Json"
		});
	}
}
