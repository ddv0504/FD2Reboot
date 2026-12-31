using UnrealBuildTool;

public class FrameDragon : ModuleRules
{
	public FrameDragon(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",              // FWidgetRenderer (map in squares between the phases)
			"RenderCore",       // its clean-up, fades
			"RHI",
			"ImageWrapper",
			"AudioExtensions"   // USoundWave (UFD2StreamWave) proxy data
		});

		PublicIncludePaths.AddRange(new string[] {
			"FrameDragon",
			"FrameDragon/FD2",
			"FrameDragon/Game"
		});

		// The ported game logic runs on its own thread and unwinds with an exception
		// when the host shuts it down (see FFD2Host::Yield).
		bEnableExceptions = true;
	}
}
