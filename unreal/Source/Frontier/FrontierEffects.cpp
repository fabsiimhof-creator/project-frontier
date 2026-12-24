#include "FrontierEffects.h"
#include "FrontierAssets.h"
#include "FrontierWorld.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

AFrontierDebris::AFrontierDebris()
{
	PrimaryActorTick.bCanEverTick = true;
	Chips = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Chips"));
	SetRootComponent(Chips);
	Chips->SetMobility(EComponentMobility::Movable);
	Chips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Chips->SetCastShadow(false);
}

void AFrontierDebris::Burst(UWorld* World, UFrontierAssets* Assets, const FVector& At, const FVector& Dir, int32 Count, float Speed, float Size, const FLinearColor& Color)
{
	if (!World || !Assets) { return; }
	AFrontierDebris* D = World->SpawnActor<AFrontierDebris>(AFrontierDebris::StaticClass(), FTransform::Identity);
	if (!D) { return; }
	D->Chips->SetStaticMesh(Assets->Mesh(FName(TEXT("Chip"))));
	D->Chips->SetMaterial(0, Assets->Tinted(EFrontierMat::Plain, Color));
	D->FloorZ = (float)At.Z - 400.f;
	TArray<FTransform> Transforms;
	for (int32 i = 0; i < Count; ++i)
	{
		FChip C;
		C.Location = At + FMath::VRand() * 4.f;
		C.Velocity = (Dir * 0.8f + FMath::VRand() * 0.8f + FVector(0, 0, 0.5f)) * (Speed * FMath::FRandRange(0.4f, 1.2f));
		C.Rotation = FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f);
		C.Spin = FRotator(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-700.f, 700.f));
		C.Scale = Size * FMath::FRandRange(0.4f, 1.3f);
		D->Data.Add(C);
		Transforms.Add(FTransform(C.Rotation, C.Location, FVector(C.Scale)));
	}
	D->Chips->AddInstances(Transforms, false, true);
}

void AFrontierDebris::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age > Life) { Destroy(); return; }
	const float Fade = FMath::Clamp((Life - Age) / 0.4f, 0.05f, 1.f);
	for (int32 i = 0; i < Data.Num(); ++i)
	{
		FChip& C = Data[i];
		C.Velocity.Z -= 980.f * DeltaSeconds;
		C.Velocity *= FMath::Max(0.f, 1.f - 1.2f * DeltaSeconds);
		C.Location += C.Velocity * DeltaSeconds;
		C.Rotation += C.Spin * DeltaSeconds;
		Chips->UpdateInstanceTransform(i, FTransform(C.Rotation, C.Location, FVector(C.Scale * Fade)), true, i == Data.Num() - 1, true);
	}
}

AFrontierFallingTree::AFrontierFallingTree()
{
	PrimaryActorTick.bCanEverTick = true;
	Trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk"));
	SetRootComponent(Trunk);
	Trunk->SetMobility(EComponentMobility::Movable);
	Trunk->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFrontierFallingTree::Start(AFrontierWorld* InWorld, UStaticMesh* Mesh, const FTransform& At, const FVector& Direction, float InHeight, float FinalAngleDeg)
{
	Owner3D = InWorld;
	Trunk->SetStaticMesh(Mesh);
	SetActorTransform(At);
	BaseRotation = At.GetRotation();
	FallDir = Direction;
	// Drehung um diese Achse kippt "oben" in Fallrichtung.
	Axis = FVector::CrossProduct(FVector::UpVector, Direction).GetSafeNormal();
	Height = InHeight;
	FinalAngle = FMath::DegreesToRadians(FinalAngleDeg);
}

void AFrontierFallingTree::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	if (!bLanded)
	{
		// Physikalisches Pendel eines am Fuss gelagerten Stabs: a = 1.5 * g / L * sin(Winkel)
		Velocity += 1.5f * 980.f / Height * FMath::Sin(FMath::Max(Angle, 0.03f)) * Dt * 1.6f;
		Angle += Velocity * Dt;
		if (Angle >= FinalAngle)
		{
			Angle = FinalAngle;
			if (Velocity > 0.35f)
			{
				if (Rest == 0.f && Owner3D) { Owner3D->OnTreeLanded(GetActorLocation(), FallDir, Height); Rest = 0.001f; }
				Velocity *= -0.16f; // kurzes Nachfedern
			}
			else { bLanded = true; }
		}
	}
	else
	{
		Rest += Dt;
		if (Rest > 1.6f)
		{
			// Krone sinkt ein und verschwindet, die Stammstuecke liegen schon da.
			AddActorWorldOffset(FVector(0, 0, -90.f * Dt));
			if (Rest > 3.2f) { Destroy(); return; }
		}
	}
	SetActorRotation(FQuat(Axis, Angle) * BaseRotation);
}
