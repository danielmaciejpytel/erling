using UnrealBuildTool;
public class ErlingTarget : TargetRules { public ErlingTarget(TargetInfo Target) : base(Target) { bOverrideBuildEnvironment=true; WindowsPlatform.Compiler=WindowsCompiler.VisualStudio2022; Type=TargetType.Game; DefaultBuildSettings=BuildSettingsVersion.V8; IncludeOrderVersion=EngineIncludeOrderVersion.Unreal5_9; ExtraModuleNames.Add("Erling"); } }


