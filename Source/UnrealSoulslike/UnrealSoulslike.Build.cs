using UnrealBuildTool;

public class UnrealSoulslike : ModuleRules
{
	public UnrealSoulslike(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"ProceduralMeshComponent",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"Landscape",
			"Niagara", // torch fire (UNR-T51)
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Json",
			"RenderCore",
			"SlateCore",
			"AssetRegistry",
			"MeshDescription",       // blood FX quad, built at runtime (UNR-T56)
			"StaticMeshDescription",
			"MindAtticMediaCapture", // capture events (UNR-T121)
			"MindAtticHeadless", // skip the title screen in a --headless run (UNR-T186)
		});
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd"); // island build helpers (brush volumes)
		}
		PublicIncludePaths.AddRange(new string[] {
			"UnrealSoulslike",
			"UnrealSoulslike/Souls",
			"UnrealSoulslike/Environment",
			"UnrealSoulslike/ThirdPerson",
			"UnrealSoulslike/ThirdPerson/Variant_Platforming",
			"UnrealSoulslike/ThirdPerson/Variant_Platforming/Animation",
			"UnrealSoulslike/ThirdPerson/Variant_Combat",
			"UnrealSoulslike/ThirdPerson/Variant_Combat/AI",
			"UnrealSoulslike/ThirdPerson/Variant_Combat/Animation",
			"UnrealSoulslike/ThirdPerson/Variant_Combat/Gameplay",
			"UnrealSoulslike/ThirdPerson/Variant_Combat/Interfaces",
			"UnrealSoulslike/ThirdPerson/Variant_Combat/UI",
			"UnrealSoulslike/ThirdPerson/Variant_SideScrolling",
			"UnrealSoulslike/ThirdPerson/Variant_SideScrolling/AI",
			"UnrealSoulslike/ThirdPerson/Variant_SideScrolling/Gameplay",
			"UnrealSoulslike/ThirdPerson/Variant_SideScrolling/Interfaces",
			"UnrealSoulslike/ThirdPerson/Variant_SideScrolling/UI"
		});
	}
}
