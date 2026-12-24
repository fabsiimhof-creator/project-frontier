#include "FrontierBuildingActor.h"
#include "FrontierAssets.h"
#include "FrontierEffects.h"
#include "FrontierWorld.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

AFrontierBuildingActor::AFrontierBuildingActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	SetRootComponent(Body);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(FName(TEXT("BlockAll")));

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Body);
	Leaf->SetMobility(EComponentMobility::Movable);
	Leaf->SetCollisionProfileName(FName(TEXT("BlockAll")));

	const TCHAR* Names[3] = { TEXT("Flame0"), TEXT("Flame1"), TEXT("Flame2") };
	for (int32 i = 0; i < 3; ++i)
	{
		Flames[i] = CreateDefaultSubobject<UStaticMeshComponent>(Names[i]);
		Flames[i]->SetupAttachment(Body);
		Flames[i]->SetMobility(EComponentMobility::Movable);
		Flames[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Flames[i]->SetCastShadow(false);
	}
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Body);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetRelativeLocation(FVector(0, 0, 75));
	Light->SetLightColor(FLinearColor(1.f, 0.48f, 0.16f));
	Light->SetAttenuationRadius(1400.f);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);

	FireSound = CreateDefaultSubobject<UAudioComponent>(TEXT("FireSound"));
	FireSound->SetupAttachment(Body);
	FireSound->bAutoActivate = false;
	FireSound->bOverrideAttenuation = true;
	FireSound->AttenuationOverrides.bAttenuate = true;
	FireSound->AttenuationOverrides.bSpatialize = true;
	FireSound->AttenuationOverrides.AttenuationShapeExtents = FVector(150.f, 0.f, 0.f);
	FireSound->AttenuationOverrides.FalloffDistance = 1300.f;
}

void AFrontierBuildingActor::Setup(UFrontierAssets* InAssets, const FFrontierBuildDef& Def, const FFrontierPiece& Piece, float BuildTime)
{
	Assets = InAssets;
	Center = Def.Center;
	Half = Def.Half;
	bCampfire = Def.bCampfire;
	Body->SetStaticMesh(Assets->Mesh(Def.Id));
	if (Def.bDoor)
	{
		Leaf->SetStaticMesh(Assets->Mesh(FName(*(Def.Id.ToString() + TEXT(".Leaf")))));
		Leaf->SetRelativeLocation(Def.Hinge);
		DoorTarget = Piece.bOpen ? 100.f : 0.f;
		DoorAngle = DoorTarget;
		Leaf->SetRelativeRotation(FRotator(0.f, DoorAngle, 0.f));
	}
	SetActorLocationAndRotation(Piece.Location, FRotator(0.f, Piece.Yaw, 0.f));
	BuildTotal = BuildTime;
	BuildLeft = BuildTime;
	if (BuildTime <= 0.f) { Finish(); }
	else { SetActorScale3D(FVector(1.f, 1.f, 0.05f)); }
}

void AFrontierBuildingActor::Finish()
{
	BuildLeft = 0.f;
	SetActorScale3D(FVector::OneVector);
	if (bCampfire)
	{
		for (TObjectPtr<UStaticMeshComponent>& F : Flames) { F->SetStaticMesh(Assets->Mesh(FName(TEXT("Flame")))); }
		Light->SetVisibility(true);
		if (USoundBase* S = Assets->Sound(FName(TEXT("Fire")))) { FireSound->SetSound(S); FireSound->Play(); }
	}
	// Tueren und Feuer brauchen Ticks, eine fertige Wand nicht.
	SetActorTickEnabled(bCampfire);
}

void AFrontierBuildingActor::SetOpen(bool bOpen)
{
	DoorTarget = bOpen ? 100.f : 0.f;
	SetActorTickEnabled(true);
}

void AFrontierBuildingActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;

	if (BuildLeft > 0.f)
	{
		// Bauanimation: waechst Schlag fuer Schlag aus dem Boden, mit Spaenen und Hammerschlaegen.
		BuildLeft -= DeltaSeconds;
		NextKnock -= DeltaSeconds;
		const float T = FMath::Clamp(1.f - BuildLeft / BuildTotal, 0.f, 1.f);
		const float Stepped = (FMath::FloorToFloat(T * 4.f) + FMath::SmoothStep(0.f, 0.45f, FMath::Frac(T * 4.f))) / 4.f;
		SetActorScale3D(FVector(1.f, 1.f, FMath::Clamp(Stepped, 0.05f, 1.f)));
		if (NextKnock <= 0.f)
		{
			NextKnock = BuildTotal / 4.f;
			const FVector Local(FMath::FRandRange(-1.f, 1.f) * Half.X, FMath::FRandRange(-1.f, 1.f) * Half.Y, FMath::Max(0.0, Center.Z + Half.Z * (2.0 * T - 1.0)));
			const FVector At = GetActorLocation() + GetActorRotation().RotateVector(Local);
			AFrontierDebris::Burst(GetWorld(), Assets, At, FVector::UpVector, 7, 170.f, 0.7f, FLinearColor(0.42f, 0.27f, 0.14f));
			AFrontierWorld::PlayAt(this, Assets, FName(TEXT("Hammer")), At, 0.8f);
		}
		if (BuildLeft <= 0.f) { Finish(); }
		return;
	}

	if (!FMath::IsNearlyEqual(DoorAngle, DoorTarget, 0.1f))
	{
		DoorAngle = FMath::FInterpTo(DoorAngle, DoorTarget, DeltaSeconds, 5.f);
		Leaf->SetRelativeRotation(FRotator(0.f, DoorAngle, 0.f));
	}
	else if (!bCampfire) { SetActorTickEnabled(false); }

	if (bCampfire)
	{
		const float Flicker = 0.75f + 0.18f * FMath::Sin(Time * 11.f) + 0.12f * FMath::Sin(Time * 23.7f + 1.f);
		Light->SetIntensity(60.f * Flicker);
		for (int32 i = 0; i < 3; ++i)
		{
			const float P = Time * (7.f + 1.7f * i) + 2.1f * i;
			const float H = (i == 0 ? 1.f : 0.68f) * (0.85f + 0.2f * FMath::Sin(P));
			Flames[i]->SetRelativeLocation(FVector(i == 0 ? 0.f : 11.f * FMath::Cos(2.5f * i), i == 0 ? 0.f : 11.f * FMath::Sin(2.5f * i), 5.f));
			Flames[i]->SetRelativeRotation(FRotator(6.f * FMath::Sin(P * 0.7f), Time * 60.f + 120.f * i, 6.f * FMath::Cos(P * 0.9f)));
			Flames[i]->SetRelativeScale3D(FVector(0.85f, 0.85f, H));
		}
	}
}
