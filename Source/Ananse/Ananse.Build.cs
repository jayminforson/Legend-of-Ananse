// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Ananse : ModuleRules
{
	public Ananse(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"CableComponent"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "UnrealJolt" }); // Jolt Physics: gameplay props

		PublicIncludePaths.AddRange(new string[] {
			"Ananse",
			"Ananse/GAS",
			"Ananse/Enemies",
			"Ananse/Camera",
			"Ananse/Staff",
			"Ananse/Silk",
			"Ananse/Abilities",
			"Ananse/Combat",
			"Ananse/Hazards",
			"Ananse/Physics",
			"Ananse/UI",
			"Ananse/Dev",
			"Ananse/World",
			"Ananse/Art",
			"Ananse/Variant_Platforming",
			"Ananse/Variant_Platforming/Animation",
			"Ananse/Variant_Combat",
			"Ananse/Variant_Combat/AI",
			"Ananse/Variant_Combat/Animation",
			"Ananse/Variant_Combat/Gameplay",
			"Ananse/Variant_Combat/Interfaces",
			"Ananse/Variant_Combat/UI",
			"Ananse/Variant_SideScrolling",
			"Ananse/Variant_SideScrolling/AI",
			"Ananse/Variant_SideScrolling/Gameplay",
			"Ananse/Variant_SideScrolling/Interfaces",
			"Ananse/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
