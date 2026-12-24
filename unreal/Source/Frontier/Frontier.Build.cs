using UnrealBuildTool;

public class Frontier : ModuleRules
{
	public Frontier(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Jede .cpp wird einzeln uebersetzt: Fehlermeldungen zeigen dann immer auf die richtige Datei.
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "InputCore", "DeveloperSettings",
			"ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription",
			"PhysicsCore", "RenderCore", "Slate", "SlateCore"
		});
	}
}
