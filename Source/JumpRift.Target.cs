using UnrealBuildTool;
public class JumpRiftTarget : TargetRules
{
    public JumpRiftTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("JumpRift");
    }
}
