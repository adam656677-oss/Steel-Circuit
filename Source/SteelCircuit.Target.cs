using UnrealBuildTool;

public class SteelCircuitTarget : TargetRules
{
	public SteelCircuitTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SteelCircuit");
	}
}
