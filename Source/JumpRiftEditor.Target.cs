using UnrealBuildTool;
public class JumpRiftEditorTarget : TargetRules
{
    public JumpRiftEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("JumpRift");
    }
}
