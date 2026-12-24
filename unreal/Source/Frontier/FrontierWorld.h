#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierBuilding.h"
#include "FrontierTerrain.h"
#include "FrontierTypes.h"
#include "FrontierWorld.generated.h"

class AFrontierBuildingActor;
class UAudioComponent;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UFrontierAssets;
class UFrontierSave;
class UInstancedStaticMeshComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

enum class EFrontierFocus : uint8 { None, Pickup, Drop, Piece };

struct FFrontierFocusHit
{
	EFrontierFocus Type = EFrontierFocus::None;
	int32 Index = INDEX_NONE;
};

struct FFrontierChopHit
{
	bool bTree = false;
	bool bBoulder = false;
	int32 Index = INDEX_NONE;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
};

/** Erzeugt und verwaltet die gesamte Welt: Gelaende, Wald, Licht, Sammelobjekte und das Dorf. */
UCLASS()
class FRONTIER_API AFrontierWorld : public AActor
{
	GENERATED_BODY()

public:
	AFrontierWorld();
	virtual void Tick(float DeltaSeconds) override;

	/** Save == nullptr: neues Spiel mit zufaelligem Seed. */
	void BuildWorld(const UFrontierSave* Save);
	void WriteSave(UFrontierSave* Save) const;

	// ---- Suchen
	FFrontierFocusHit FindFocus(const FVector& Eye, const FVector& Dir) const;
	FFrontierChopHit FindChop(const FVector& Eye, const FVector& Dir, float Range) const;
	bool IsNearWorkbench(const FVector& At) const;
	bool IsTreeInFootprint(const FFrontierBuildDef& Def, const FVector& Loc, float Yaw) const;
	/** Trifft Gelaende oder Gebaeude. */
	FVector AimPoint(const FVector& Eye, const FVector& Dir, float Range, const AActor* Ignore) const;

	// ---- Sammeln und Abbauen
	FFrontierStack PickupContent(int32 Index) const;
	void TakePickup(int32 Index);
	void TakeDrop(int32 Index);
	void AddDrop(FName Item, int32 Count, const FVector& At, float Yaw, float RevealDelay = 0.f);
	/** Rueckgabe true: Baum faellt. */
	bool HitTree(int32 Index, float Damage, const FVector& PushDir);
	/** Rueckgabe true: Fels zerbricht. */
	bool HitBoulder(int32 Index, float Damage);
	float TreeHealthFraction(int32 Index) const;
	float BoulderHealthFraction(int32 Index) const;
	void OnTreeLanded(const FVector& Base, const FVector& Dir, float Height);

	// ---- Dorf
	int32 AddPiece(const FFrontierPiece& Piece, float BuildTime);
	void RemovePiece(int32 Index);
	void TogglePiece(int32 Index);

	static void PlayAt(const UObject* Context, const UFrontierAssets* Assets, FName Sound, const FVector& At, float Volume = 1.f, float Pitch = 1.f);

	UFrontierAssets* GetAssets() const { return Assets; }
	static float MaxTreeHealth(int32 Variant, float Scale);
	FString ClockText() const;

	FFrontierTerrain Terrain;
	UPROPERTY() TArray<FFrontierPiece> Pieces;
	UPROPERTY() TArray<FFrontierDrop> Drops;
	/** Uhrzeit 0..24. */
	float DayTime = 9.f;
	/** Echte Minuten pro Spieltag. */
	static constexpr float DayMinutes = 24.f;

private:
	UInstancedStaticMeshComponent* NewInstances(UStaticMesh* Mesh, bool bCollision, bool bShadow, float CullDistance);
	void BuildTerrainMesh();
	void BuildForest();
	void HideInstance(UInstancedStaticMeshComponent* Comp, int32 Instance);
	void AddStump(int32 TreeIndex);
	void UpdateLight(float DeltaSeconds);
	void UpdateGrass(const FVector& Around, bool bAll);
	void FillGrassTile(int32 Slot, int32 TX, int32 TY);
	void MarkGrassDirty(const FVector& At);
	void SpawnPieceActor(int32 Index, float BuildTime);
	void SpawnDropMesh(int32 Index, bool bHidden);
	FVector ViewLocation() const;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY() TObjectPtr<UPostProcessComponent> PostProcess;
	UPROPERTY() TObjectPtr<UAudioComponent> DaySound;
	UPROPERTY() TObjectPtr<UAudioComponent> NightSound;
	UPROPERTY() TObjectPtr<UAudioComponent> RiverSound;

	UPROPERTY() TObjectPtr<UFrontierAssets> Assets;
	UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> TerrainChunks;
	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Water;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> TreeComps;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> BoulderComps;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PickupComps;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> ShrubComps;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> GrassTiles;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> StumpComp;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> BerryBushComp;
	UPROPERTY() TArray<TObjectPtr<AFrontierBuildingActor>> PieceActors;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> DropMeshes;

	/** Instanz-Nummer je Objekt; INDEX_NONE = gefaellt, zerbrochen oder gesammelt. */
	TArray<int32> TreeInstance;
	TArray<int32> BoulderInstance;
	TArray<int32> PickupInstance;
	TMap<int32, float> TreeHealth;
	TMap<int32, float> BoulderHealth;
	TArray<float> DropDelay;

	struct FShake { int32 Tree; float Time; FVector Dir; };
	TArray<FShake> Shakes;

	struct FGrassTile { int32 X = MAX_int32; int32 Y = MAX_int32; bool bDirty = true; };
	TArray<FGrassTile> GrassState;
	static constexpr int32 GrassRadius = 4;
	static constexpr float GrassTileSize = 1100.f;
	float RiverTimer = 0.f;
};
