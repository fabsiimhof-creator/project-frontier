#pragma once

#include "CoreMinimal.h"
#include "FrontierTypes.h"

/**
 * Zentrale Spieldaten. Neue Gegenstaende, Rezepte und Gebaeude werden NUR in
 * FrontierDatabase.cpp eingetragen; Menues, Freischaltung, Kosten, Speichern und
 * Platzierung benutzen sie dann automatisch.
 */
struct FFrontierItemDef
{
	FName Id;
	FString Name;
	FString Info;
	int32 MaxStack = 50;
	/** Schaden gegen Baeume und Felsen, Zeit pro Schlag. 0 = kein Werkzeug. */
	float TreeDamage = 0.f;
	float RockDamage = 0.f;
	float SwingTime = 0.8f;
	/** XP pro gesammeltem Stueck. */
	int32 GatherXP = 1;
	bool IsTool() const { return TreeDamage > 0.f || RockDamage > 0.f; }
};

struct FFrontierRecipe
{
	FName Id;
	FName Output;
	int32 OutputCount = 1;
	/** Zusaetzliche Stueckzahl, wenn eine Werkbank in der Naehe steht. */
	int32 WorkbenchBonus = 0;
	int32 UnlockLevel = 1;
	int32 XP = 5;
	TArray<FFrontierCost> Cost;
};

/** Bestimmt, woran ein Bauteil einrastet. */
enum class EFrontierSnap : uint8 { Foundation, Floor, Wall, Roof, Gable, Stairs, Fence, Free };

struct FFrontierBuildDef
{
	FName Id;
	FString Name;
	FString Info;
	EFrontierSnap Snap = EFrontierSnap::Free;
	/** Platzbedarf im lokalen Raum (Mitte und halbe Groesse). */
	FVector Center = FVector::ZeroVector;
	FVector Half = FVector(50.f);
	int32 UnlockLevel = 1;
	int32 XP = 5;
	int32 StorageSlots = 0;
	bool bDoor = false;
	/** Tuerangel im lokalen Raum. */
	FVector Hinge = FVector::ZeroVector;
	bool bWorkbench = false;
	bool bCampfire = false;
	TArray<FFrontierCost> Cost;
};

struct FFrontierObjective
{
	FString Text;
	FName Counter;
	int32 Needed = 1;
};

class FFrontierDatabase
{
public:
	static const FFrontierDatabase& Get();

	TArray<FFrontierItemDef> Items;
	TArray<FFrontierRecipe> Recipes;
	TArray<FFrontierBuildDef> Builds;
	TArray<FFrontierObjective> Objectives;

	const FFrontierItemDef* FindItem(FName Id) const;
	const FFrontierRecipe* FindRecipe(FName Id) const;
	const FFrontierBuildDef* FindBuild(FName Id) const;
	/** Anzeigename fuer Gegenstand, Rezept oder Bauteil. */
	FString NameOf(FName Id) const;

	static bool CanPay(const FFrontierInventory& Inv, const TArray<FFrontierCost>& Cost);
	static bool Pay(FFrontierInventory& Inv, const TArray<FFrontierCost>& Cost);
	/** Stellt ein Rezept her. Aendert das Inventar nur, wenn alles klappt. */
	static bool Craft(FFrontierInventory& Inv, const FFrontierRecipe& Recipe, bool bNearWorkbench);

private:
	FFrontierDatabase();
};
