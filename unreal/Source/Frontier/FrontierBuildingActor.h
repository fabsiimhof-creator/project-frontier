#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierDatabase.h"
#include "FrontierBuildingActor.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UAudioComponent;
class UFrontierAssets;

/** Ein platziertes Bauteil in der Welt. */
UCLASS()
class FRONTIER_API AFrontierBuildingActor : public AActor
{
	GENERATED_BODY()

public:
	AFrontierBuildingActor();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(UFrontierAssets* InAssets, const FFrontierBuildDef& Def, const FFrontierPiece& Piece, float BuildTime);
	void SetOpen(bool bOpen);
	bool IsUnderConstruction() const { return BuildLeft > 0.f; }

private:
	void Finish();

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Leaf;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Flames[3];
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	UPROPERTY() TObjectPtr<UAudioComponent> FireSound;
	UPROPERTY() TObjectPtr<UFrontierAssets> Assets;

	FVector Center = FVector::ZeroVector;
	FVector Half = FVector::ZeroVector;
	float BuildTotal = 0.f;
	float BuildLeft = 0.f;
	float NextKnock = 0.f;
	float DoorAngle = 0.f;
	float DoorTarget = 0.f;
	float Time = 0.f;
	bool bCampfire = false;
};
