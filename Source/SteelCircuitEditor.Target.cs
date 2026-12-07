using UnrealBuildTool;

public class SteelCircuitEditorTarget : TargetRules
{
	public SteelCircuitEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SteelCircuit");
	}
}
