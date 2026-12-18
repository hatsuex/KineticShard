using UnrealBuildTool;
using System.Collections.Generic;

public class KineticShardTarget : TargetRules
{
	public KineticShardTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("KineticShard");
	}
}
