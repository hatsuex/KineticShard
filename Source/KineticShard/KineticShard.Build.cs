using UnrealBuildTool;

public class KineticShard : ModuleRules
{
	public KineticShard(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "AIModule"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"RenderCore", "Slate", "SlateCore", "UMG", "ApplicationCore"
		});
	}
}
