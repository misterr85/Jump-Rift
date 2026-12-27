using UnrealBuildTool;
public class JumpRift : ModuleRules
{
    public JumpRift(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core", "CoreUObject", "Engine", "InputCore", "Json", "ImageWrapper", "ImageCore"});
        PrivateDependencyModuleNames.AddRange(new[] {"ApplicationCore", "Slate", "SlateCore", "RenderCore", "RHI"});
    }
}
