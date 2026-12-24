#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierTypes.h"
#include "FrontierSave.generated.h"

/** Alles, was einen Neustart ueberlebt. Datei: Saved/SaveGames/Frontier.sav */
UCLASS()
class FRONTIER_API UFrontierSave : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* SlotName() { return TEXT("Frontier"); }

	UPROPERTY() int32 Version = 1;
	UPROPERTY() int32 Seed = 0;
	UPROPERTY() float DayTime = 9.f;
	UPROPERTY() float MouseSensitivity = 1.7f;

	UPROPERTY() FVector PlayerLocation = FVector::ZeroVector;
	UPROPERTY() FRotator PlayerView = FRotator::ZeroRotator;
	UPROPERTY() float Stamina = 100.f;
	UPROPERTY() int32 HotbarIndex = 0;
	UPROPERTY() FFrontierInventory Inventory;
	UPROPERTY() FFrontierProgress Progress;

	/** Index in FFrontierTerrain::Trees / Boulders / Pickups. */
	UPROPERTY() TArray<int32> FelledTrees;
	UPROPERTY() TArray<int32> BrokenBoulders;
	UPROPERTY() TArray<int32> TakenPickups;
	/** Angeschlagene Baeume und Felsen: Index -> Restleben. */
	UPROPERTY() TMap<int32, float> TreeHealth;
	UPROPERTY() TMap<int32, float> BoulderHealth;

	UPROPERTY() TArray<FFrontierPiece> Pieces;
	UPROPERTY() TArray<FFrontierDrop> Drops;
};
