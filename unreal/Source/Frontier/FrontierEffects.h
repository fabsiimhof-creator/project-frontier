#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FrontierEffects.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UFrontierAssets;
class AFrontierWorld;

/** Kurzlebige Holzspaene, Steinsplitter oder Staub. */
UCLASS()
class FRONTIER_API AFrontierDebris : public AActor
{
	GENERATED_BODY()

public:
	AFrontierDebris();
	virtual void Tick(float DeltaSeconds) override;

	static void Burst(UWorld* World, UFrontierAssets* Assets, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Size, const FLinearColor& Color);

private:
	struct FChip { FVector Location; FVector Velocity; FRotator Rotation; FRotator Spin; float Scale; };

	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Chips;
	TArray<FChip> Data;
	float Age = 0.f;
	float FloorZ = 0.f;
	static constexpr float Life = 1.5f;
};

/** Kippender Baum. Verschwindet nach dem Aufprall; zurueck bleiben Stumpf und Stammstuecke. */
UCLASS()
class FRONTIER_API AFrontierFallingTree : public AActor
{
	GENERATED_BODY()

public:
	AFrontierFallingTree();
	virtual void Tick(float DeltaSeconds) override;
	void Start(AFrontierWorld* InWorld, UStaticMesh* Mesh, const FTransform& At, const FVector& Direction, float Height, float FinalAngleDeg);

private:
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Trunk;
	UPROPERTY() TObjectPtr<AFrontierWorld> Owner3D;
	FVector Axis = FVector::RightVector;
	FVector FallDir = FVector::ForwardVector;
	FQuat BaseRotation = FQuat::Identity;
	float Angle = 0.01f;
	float Velocity = 0.05f;
	float Height = 1500.f;
	float FinalAngle = 1.5f;
	float Rest = 0.f;
	bool bLanded = false;
};
