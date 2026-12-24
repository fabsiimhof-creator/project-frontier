#include "FrontierWorld.h"
#include "Frontier.h"
#include "FrontierAssets.h"
#include "FrontierBuildingActor.h"
#include "FrontierEffects.h"
#include "FrontierModels.h"
#include "FrontierSave.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

AFrontierWorld::AFrontierWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(10.f);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetCastShadows(true);

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetIntensity(0.f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Moon->SetAtmosphereSunLight(false);

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.018f);
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetVolumetricFog(true);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_AutoExposureMinBrightness = true;
	PostProcess->Settings.AutoExposureMinBrightness = -0.5f;
	PostProcess->Settings.bOverride_AutoExposureMaxBrightness = true;
	PostProcess->Settings.AutoExposureMaxBrightness = 6.f;
	PostProcess->Settings.bOverride_BloomIntensity = true;
	PostProcess->Settings.BloomIntensity = 0.45f;
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.3f;

	auto MakeAudio = [this](const TCHAR* Name)
	{
		UAudioComponent* A = CreateDefaultSubobject<UAudioComponent>(Name);
		A->SetupAttachment(Root);
		A->bAutoActivate = false;
		A->bAllowSpatialization = false;
		return A;
	};
	DaySound = MakeAudio(TEXT("DaySound"));
	NightSound = MakeAudio(TEXT("NightSound"));
	RiverSound = MakeAudio(TEXT("RiverSound"));
	RiverSound->bAllowSpatialization = true;
	RiverSound->bOverrideAttenuation = true;
	RiverSound->AttenuationOverrides.bAttenuate = true;
	RiverSound->AttenuationOverrides.bSpatialize = true;
	RiverSound->AttenuationOverrides.AttenuationShapeExtents = FVector(300.f, 0.f, 0.f);
	RiverSound->AttenuationOverrides.FalloffDistance = 3500.f;
}

// ==================================================================== Aufbau

void AFrontierWorld::BuildWorld(const UFrontierSave* Save)
{
	const double Begin = FPlatformTime::Seconds();
	Assets = NewObject<UFrontierAssets>(this);
	Assets->Load();

	Terrain.Generate(Save ? Save->Seed : FMath::RandRange(1, 999999));
	TreeInstance.Init(0, Terrain.Trees.Num());
	BoulderInstance.Init(0, Terrain.Boulders.Num());
	PickupInstance.Init(0, Terrain.Pickups.Num());

	if (Save)
	{
		DayTime = Save->DayTime;
		TreeHealth = Save->TreeHealth;
		BoulderHealth = Save->BoulderHealth;
		for (const int32 I : Save->FelledTrees) { if (TreeInstance.IsValidIndex(I)) { TreeInstance[I] = INDEX_NONE; } }
		for (const int32 I : Save->BrokenBoulders) { if (BoulderInstance.IsValidIndex(I)) { BoulderInstance[I] = INDEX_NONE; } }
		for (const int32 I : Save->TakenPickups) { if (PickupInstance.IsValidIndex(I)) { PickupInstance[I] = INDEX_NONE; } }
	}

	BuildTerrainMesh();
	BuildForest();

	if (Save)
	{
		for (const FFrontierPiece& P : Save->Pieces) { AddPiece(P, 0.f); }
		for (const FFrontierDrop& D : Save->Drops) { AddDrop(D.Item, D.Count, D.Location, D.Yaw); }
	}

	const int32 Side = GrassRadius * 2 + 1;
	GrassState.SetNum(Side * Side);
	for (int32 i = 0; i < Side * Side; ++i) { GrassTiles.Add(NewInstances(Assets->GrassMesh(), false, false, 4800.f)); }
	UpdateGrass(Save ? Save->PlayerLocation : FVector::ZeroVector, true);
	UpdateLight(0.f);

	if (USoundBase* S = Assets->Sound(FName(TEXT("ForestDay")))) { DaySound->SetSound(S); DaySound->Play(); }
	if (USoundBase* S = Assets->Sound(FName(TEXT("ForestNight")))) { NightSound->SetSound(S); NightSound->Play(); }
	if (USoundBase* S = Assets->Sound(FName(TEXT("River")))) { RiverSound->SetSound(S); RiverSound->Play(); }

	UE_LOG(LogFrontier, Log, TEXT("Welt %d gebaut: %d Baeume, %d Sammelobjekte, %.1f s"), Terrain.Seed, Terrain.Trees.Num(), Terrain.Pickups.Num(), FPlatformTime::Seconds() - Begin);
}

void AFrontierWorld::BuildTerrainMesh()
{
	const int32 Chunk = 40;
	const int32 Num = FFrontierTerrain::GridSize / Chunk;
	const float Cell = FFrontierTerrain::Cell, Half = FFrontierTerrain::HalfSize;
	for (int32 CY = 0; CY < Num; ++CY)
	{
		for (int32 CX = 0; CX < Num; ++CX)
		{
			TArray<FVector> Verts, Normals;
			TArray<FVector2D> UVs;
			TArray<FColor> Colors;
			TArray<FProcMeshTangent> Tangents;
			TArray<int32> Tris;
			for (int32 Y = 0; Y <= Chunk; ++Y)
			{
				for (int32 X = 0; X <= Chunk; ++X)
				{
					const int32 GX = CX * Chunk + X, GY = CY * Chunk + Y;
					const float WX = (float)GX * Cell - Half, WY = (float)GY * Cell - Half;
					Verts.Add(FVector(WX, WY, Terrain.GridHeight(GX, GY)));
					Normals.Add(Terrain.NormalAt(WX, WY));
					UVs.Add(FVector2D(WX / 300.f, WY / 300.f));
					Colors.Add(Terrain.GroundColor(GX, GY));
					Tangents.Add(FProcMeshTangent(1.f, 0.f, 0.f));
				}
			}
			for (int32 Y = 0; Y < Chunk; ++Y)
			{
				for (int32 X = 0; X < Chunk; ++X)
				{
					const int32 V00 = Y * (Chunk + 1) + X, V10 = V00 + 1, V01 = V00 + Chunk + 1, V11 = V01 + 1;
					Tris.Add(V00); Tris.Add(V01); Tris.Add(V10);
					Tris.Add(V10); Tris.Add(V01); Tris.Add(V11);
				}
			}
			UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
			Mesh->SetupAttachment(Root);
			Mesh->bUseComplexAsSimpleCollision = true;
			Mesh->bUseAsyncCooking = false;
			Mesh->SetCollisionProfileName(FName(TEXT("BlockAll")));
			Mesh->RegisterComponent();
			Mesh->CreateMeshSection(0, Verts, Tris, Normals, UVs, Colors, Tangents, true);
			Mesh->SetMaterial(0, Assets->Material(EFrontierMat::Ground));
			TerrainChunks.Add(Mesh);
		}
	}

	// Wasserflaeche: liegt ueberall auf Hoehe 0 und ist nur dort sichtbar, wo das Gelaende tiefer liegt.
	Water = NewObject<UProceduralMeshComponent>(this);
	Water->SetupAttachment(Root);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);
	Water->RegisterComponent();
	TArray<FVector> V, N;
	TArray<FVector2D> U;
	TArray<FColor> C;
	TArray<FProcMeshTangent> T;
	TArray<int32> I;
	const int32 W = 24;
	for (int32 Y = 0; Y <= W; ++Y)
	{
		for (int32 X = 0; X <= W; ++X)
		{
			const float WX = FMath::Lerp(-Half, Half, (float)X / W), WY = FMath::Lerp(-Half, Half, (float)Y / W);
			V.Add(FVector(WX, WY, FFrontierTerrain::WaterZ));
			N.Add(FVector::UpVector);
			U.Add(FVector2D(WX / 400.f, WY / 400.f));
			C.Add(FColor::White);
			T.Add(FProcMeshTangent(1.f, 0.f, 0.f));
			if (X < W && Y < W)
			{
				const int32 A = Y * (W + 1) + X;
				I.Add(A); I.Add(A + W + 1); I.Add(A + 1);
				I.Add(A + 1); I.Add(A + W + 1); I.Add(A + W + 2);
			}
		}
	}
	Water->CreateMeshSection(0, V, I, N, U, C, T, false);
	Water->SetMaterial(0, Assets->Material(EFrontierMat::Water));
}

UInstancedStaticMeshComponent* AFrontierWorld::NewInstances(UStaticMesh* Mesh, bool bCollision, bool bShadow, float CullDistance)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetupAttachment(Root);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	if (bCollision) { C->SetCollisionProfileName(FName(TEXT("BlockAll"))); }
	else { C->SetCollisionEnabled(ECollisionEnabled::NoCollision); }
	C->SetCastShadow(bShadow);
	if (CullDistance > 0.f) { C->SetCullDistances(FMath::RoundToInt(CullDistance * 0.8f), FMath::RoundToInt(CullDistance)); }
	C->RegisterComponent();
	return C;
}

static FTransform SpawnTransform(const FFrontierSpawn& S, float Sink = 0.f)
{
	return FTransform(FRotator(0.f, S.Yaw, 0.f), S.Location - FVector(0, 0, Sink), FVector(S.Scale));
}

void AFrontierWorld::BuildForest()
{
	auto Fill = [](const TArray<FFrontierSpawn>& Spawns, TArray<int32>& Instances, const TArray<TObjectPtr<UInstancedStaticMeshComponent>>& Comps, float Sink)
	{
		TArray<TArray<FTransform>> Lists;
		Lists.SetNum(Comps.Num());
		for (int32 i = 0; i < Spawns.Num(); ++i)
		{
			if (Instances[i] == INDEX_NONE) { continue; }
			Instances[i] = Lists[Spawns[i].Variant].Add(SpawnTransform(Spawns[i], Sink));
		}
		for (int32 c = 0; c < Comps.Num(); ++c) { Comps[c]->AddInstances(Lists[c], false, true); }
	};

	for (int32 i = 0; i < FFrontierModels::NumTrees; ++i) { TreeComps.Add(NewInstances(Assets->TreeMesh(i), true, true, 0.f)); }
	for (int32 i = 0; i < 3; ++i) { BoulderComps.Add(NewInstances(Assets->BoulderMesh(i), true, true, 0.f)); }
	for (int32 i = 0; i < (int32)EFrontierPickup::Num; ++i)
	{
		PickupComps.Add(NewInstances(Assets->Mesh(FName(*FString::Printf(TEXT("Pickup%d"), i))), false, true, 7000.f));
	}
	Fill(Terrain.Trees, TreeInstance, TreeComps, 8.f);
	Fill(Terrain.Boulders, BoulderInstance, BoulderComps, 0.f);
	Fill(Terrain.Pickups, PickupInstance, PickupComps, 0.f);

	const TCHAR* ShrubNames[3] = { TEXT("Bush"), TEXT("Fern"), TEXT("Flower") };
	TArray<int32> ShrubInstance;
	ShrubInstance.Init(0, Terrain.Shrubs.Num());
	for (int32 i = 0; i < 3; ++i) { ShrubComps.Add(NewInstances(Assets->Mesh(FName(ShrubNames[i])), false, i == 0, i == 0 ? 12000.f : 6500.f)); }
	Fill(Terrain.Shrubs, ShrubInstance, ShrubComps, 0.f);

	StumpComp = NewInstances(Assets->Mesh(FName(TEXT("Stump"))), true, true, 0.f);
	for (int32 i = 0; i < TreeInstance.Num(); ++i) { if (TreeInstance[i] == INDEX_NONE) { AddStump(i); } }

	// Abgeerntete Beerenbuesche bleiben als Busch stehen.
	BerryBushComp = NewInstances(Assets->Mesh(FName(TEXT("Bush"))), false, true, 12000.f);
	for (int32 i = 0; i < PickupInstance.Num(); ++i)
	{
		if (PickupInstance[i] == INDEX_NONE && Terrain.Pickups[i].Variant == (int32)EFrontierPickup::Berry) { BerryBushComp->AddInstance(SpawnTransform(Terrain.Pickups[i]), true); }
	}
}

void AFrontierWorld::AddStump(int32 TreeIndex)
{
	const FFrontierSpawn& S = Terrain.Trees[TreeIndex];
	const float K = S.Scale * FFrontierModels::TrunkRadius(S.Variant) / 25.f;
	StumpComp->AddInstance(FTransform(FRotator(0.f, S.Yaw, 0.f), S.Location, FVector(K, K, FMath::Clamp(K, 0.7f, 1.2f))), true);
}

void AFrontierWorld::HideInstance(UInstancedStaticMeshComponent* Comp, int32 Instance)
{
	// Nicht entfernen, sondern tief unter die Karte schieben: so bleiben alle anderen Nummern gueltig.
	FTransform T;
	if (Comp && Comp->GetInstanceTransform(Instance, T, true))
	{
		T.SetLocation(T.GetLocation() - FVector(0, 0, 200000.0));
		Comp->UpdateInstanceTransform(Instance, T, true, true, true);
	}
}

// ==================================================================== Speichern

void AFrontierWorld::WriteSave(UFrontierSave* Save) const
{
	Save->Seed = Terrain.Seed;
	Save->DayTime = DayTime;
	Save->TreeHealth = TreeHealth;
	Save->BoulderHealth = BoulderHealth;
	Save->FelledTrees.Reset();
	Save->BrokenBoulders.Reset();
	Save->TakenPickups.Reset();
	for (int32 i = 0; i < TreeInstance.Num(); ++i) { if (TreeInstance[i] == INDEX_NONE) { Save->FelledTrees.Add(i); } }
	for (int32 i = 0; i < BoulderInstance.Num(); ++i) { if (BoulderInstance[i] == INDEX_NONE) { Save->BrokenBoulders.Add(i); } }
	for (int32 i = 0; i < PickupInstance.Num(); ++i) { if (PickupInstance[i] == INDEX_NONE) { Save->TakenPickups.Add(i); } }
	Save->Pieces = Pieces;
	Save->Drops = Drops;
}

// ==================================================================== Suchen

FFrontierFocusHit AFrontierWorld::FindFocus(const FVector& Eye, const FVector& Dir) const
{
	FFrontierFocusHit Best;
	double BestScore = 0.80; // Mindest-Genauigkeit des Blicks
	const double Reach = 270.0;
	auto Consider = [&](const FVector& At, EFrontierFocus Type, int32 Index)
	{
		const FVector To = At - Eye;
		const double Dist = To.Size();
		if (Dist > Reach) { return; }
		// Nahe Dinge am Boden sind verzeihlicher anzuvisieren.
		const double Score = FVector::DotProduct(To / FMath::Max(Dist, 1.0), Dir) - Dist * 0.0002;
		if (Score > BestScore) { BestScore = Score; Best.Type = Type; Best.Index = Index; }
	};
	for (int32 i = 0; i < Terrain.Pickups.Num(); ++i)
	{
		if (PickupInstance[i] == INDEX_NONE) { continue; }
		const FFrontierSpawn& S = Terrain.Pickups[i];
		if (FMath::Abs(S.Location.X - Eye.X) > Reach || FMath::Abs(S.Location.Y - Eye.Y) > Reach) { continue; }
		Consider(S.Location + FVector(0, 0, S.Variant == (int32)EFrontierPickup::Berry ? 35.0 : 8.0), EFrontierFocus::Pickup, i);
	}
	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		if (DropDelay[i] <= 0.f) { Consider(Drops[i].Location + FVector(0, 0, 14), EFrontierFocus::Drop, i); }
	}
	if (Best.Type != EFrontierFocus::None) { return Best; }

	// Gebaeude ueber einen echten Strahl, damit man nicht durch Waende greift.
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("FrontierFocus")), false);
	Params.AddIgnoredActor(UGameplayStatics::GetPlayerPawn(this, 0));
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 330.0, ECC_Visibility, Params))
	{
		for (int32 i = 0; i < PieceActors.Num(); ++i)
		{
			if (PieceActors[i] && PieceActors[i] == Hit.GetActor()) { Best.Type = EFrontierFocus::Piece; Best.Index = i; return Best; }
		}
	}
	// Offene Tueren: auch der freie Durchgang reagiert.
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		const FFrontierBuildDef* Def = DB.FindBuild(Pieces[i].Id);
		if (!Def || !Def->bDoor || !Pieces[i].bOpen) { continue; }
		const FVector Mid = Pieces[i].Location + FRotator(0.f, Pieces[i].Yaw, 0.f).RotateVector(Def->Hinge + FVector(50, 0, 110));
		Consider(Mid, EFrontierFocus::Piece, i);
	}
	return Best;
}

FFrontierChopHit AFrontierWorld::FindChop(const FVector& Eye, const FVector& Dir, float Range) const
{
	FFrontierChopHit Best;
	const FVector2D Flat = FVector2D(Dir.X, Dir.Y).GetSafeNormal();
	double BestDist = Range;

	for (int32 i = 0; i < Terrain.Trees.Num(); ++i)
	{
		const FFrontierSpawn& T = Terrain.Trees[i];
		const double DX = T.Location.X - Eye.X, DY = T.Location.Y - Eye.Y;
		if (FMath::Abs(DX) > 400.0 || FMath::Abs(DY) > 400.0 || TreeInstance[i] == INDEX_NONE) { continue; }
		const double Rad = FFrontierModels::TrunkRadius(T.Variant) * T.Scale;
		const double Dist = FMath::Sqrt(DX * DX + DY * DY);
		const double Surface = Dist - Rad;
		const double Along = DX * Flat.X + DY * Flat.Y;
		const double Side = FMath::Abs(DX * Flat.Y - DY * Flat.X);
		if (Surface > BestDist || Along <= 0.0 || Side > Rad + 28.0) { continue; }
		BestDist = Surface;
		Best = FFrontierChopHit();
		Best.bTree = true;
		Best.Index = i;
		Best.Normal = FVector(-DX / Dist, -DY / Dist, 0.0);
		const double Z = FMath::Clamp(Eye.Z - 45.0 + Dir.Z * 90.0, T.Location.Z + 35.0, T.Location.Z + 190.0);
		Best.Point = FVector(T.Location.X, T.Location.Y, Z) + Best.Normal * Rad;
	}
	for (int32 i = 0; i < Terrain.Boulders.Num(); ++i)
	{
		const FFrontierSpawn& B = Terrain.Boulders[i];
		if (BoulderInstance[i] == INDEX_NONE) { continue; }
		const FVector To = B.Location + FVector(0, 0, 30.0 * B.Scale) - Eye;
		const double Rad = 95.0 * B.Scale;
		const double Along = FVector::DotProduct(To, Dir);
		if (Along <= 0.0 || To.Size() - Rad > BestDist) { continue; }
		if ((To - Dir * Along).Size() > Rad) { continue; }
		BestDist = To.Size() - Rad;
		Best = FFrontierChopHit();
		Best.bBoulder = true;
		Best.Index = i;
		Best.Normal = -To.GetSafeNormal();
		Best.Point = Eye + To + Best.Normal * Rad * 0.8;
	}
	return Best;
}

bool AFrontierWorld::IsNearWorkbench(const FVector& At) const
{
	for (const FFrontierPiece& P : Pieces)
	{
		const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(P.Id);
		if (Def && Def->bWorkbench && FVector::DistSquared(P.Location, At) < FMath::Square(450.0)) { return true; }
	}
	return false;
}

bool AFrontierWorld::IsTreeInFootprint(const FFrontierBuildDef& Def, const FVector& Loc, float Yaw) const
{
	for (int32 i = 0; i < Terrain.Trees.Num(); ++i)
	{
		const FFrontierSpawn& T = Terrain.Trees[i];
		if (TreeInstance[i] == INDEX_NONE || FMath::Abs(T.Location.X - Loc.X) > 600.0 || FMath::Abs(T.Location.Y - Loc.Y) > 600.0) { continue; }
		if (FFrontierBuildRules::HitsCircle(Def, Loc, Yaw, T.Location, FFrontierModels::TrunkRadius(T.Variant) * T.Scale + 10.f, 800.f)) { return true; }
	}
	for (int32 i = 0; i < Terrain.Boulders.Num(); ++i)
	{
		const FFrontierSpawn& B = Terrain.Boulders[i];
		if (BoulderInstance[i] == INDEX_NONE || FMath::Abs(B.Location.X - Loc.X) > 700.0 || FMath::Abs(B.Location.Y - Loc.Y) > 700.0) { continue; }
		if (FFrontierBuildRules::HitsCircle(Def, Loc, Yaw, B.Location, 85.f * B.Scale, 90.f * B.Scale)) { return true; }
	}
	return false;
}

FVector AFrontierWorld::AimPoint(const FVector& Eye, const FVector& Dir, float Range, const AActor* Ignore) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(FName(TEXT("FrontierAim")), false);
	Params.AddIgnoredActor(Ignore);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * Range, ECC_Visibility, Params)) { return Hit.ImpactPoint; }
	return Eye + Dir * FMath::Min(Range, 480.f);
}

// ==================================================================== Sammeln und Abbauen

FFrontierStack AFrontierWorld::PickupContent(int32 Index) const
{
	static const TCHAR* Items[(int32)EFrontierPickup::Num] = { TEXT("Branch"), TEXT("Stone"), TEXT("Fiber"), TEXT("Berry"), TEXT("Mushroom"), TEXT("Pinecone") };
	static const int32 Counts[(int32)EFrontierPickup::Num] = { 1, 2, 2, 4, 2, 1 };
	FFrontierStack S;
	if (Terrain.Pickups.IsValidIndex(Index))
	{
		S.Item = FName(Items[Terrain.Pickups[Index].Variant]);
		S.Count = Counts[Terrain.Pickups[Index].Variant];
	}
	return S;
}

void AFrontierWorld::TakePickup(int32 Index)
{
	if (!PickupInstance.IsValidIndex(Index) || PickupInstance[Index] == INDEX_NONE) { return; }
	const FFrontierSpawn& S = Terrain.Pickups[Index];
	HideInstance(PickupComps[S.Variant], PickupInstance[Index]);
	PickupInstance[Index] = INDEX_NONE;
	if (S.Variant == (int32)EFrontierPickup::Berry) { BerryBushComp->AddInstance(SpawnTransform(S), true); }
}

void AFrontierWorld::AddDrop(FName Item, int32 Count, const FVector& At, float Yaw, float RevealDelay)
{
	FFrontierDrop D;
	D.Item = Item;
	D.Count = Count;
	D.Location = At;
	D.Yaw = Yaw;
	const int32 Index = Drops.Add(D);
	DropDelay.Add(RevealDelay);
	DropMeshes.Add(nullptr);
	SpawnDropMesh(Index, RevealDelay > 0.f);
}

void AFrontierWorld::SpawnDropMesh(int32 Index, bool bHidden)
{
	const FFrontierDrop& D = Drops[Index];
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Root);
	C->SetMobility(EComponentMobility::Movable);
	const TCHAR* Model = TEXT("Bundle");
	if (D.Item == FName(TEXT("Wood"))) { Model = TEXT("Log"); }
	else if (D.Item == FName(TEXT("Plank"))) { Model = TEXT("Plank"); }
	C->SetStaticMesh(Assets->Mesh(FName(Model)));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	C->SetWorldLocationAndRotation(D.Location, FRotator(0.f, D.Yaw, 0.f));
	C->SetVisibility(!bHidden);
	DropMeshes[Index] = C;
}

void AFrontierWorld::TakeDrop(int32 Index)
{
	if (!Drops.IsValidIndex(Index)) { return; }
	if (DropMeshes[Index]) { DropMeshes[Index]->DestroyComponent(); }
	Drops.RemoveAt(Index);
	DropDelay.RemoveAt(Index);
	DropMeshes.RemoveAt(Index);
}

float AFrontierWorld::MaxTreeHealth(int32 Variant, float Scale)
{
	return FMath::RoundToFloat(FFrontierModels::TrunkRadius(Variant) * Scale * 4.f);
}

float AFrontierWorld::TreeHealthFraction(int32 Index) const
{
	const float* H = TreeHealth.Find(Index);
	return H ? *H / MaxTreeHealth(Terrain.Trees[Index].Variant, Terrain.Trees[Index].Scale) : 1.f;
}

static float MaxBoulderHealth(float Scale) { return 120.f * Scale; }

float AFrontierWorld::BoulderHealthFraction(int32 Index) const
{
	const float* H = BoulderHealth.Find(Index);
	return H ? *H / MaxBoulderHealth(Terrain.Boulders[Index].Scale) : 1.f;
}

bool AFrontierWorld::HitTree(int32 Index, float Damage, const FVector& PushDir)
{
	if (!TreeInstance.IsValidIndex(Index) || TreeInstance[Index] == INDEX_NONE) { return false; }
	const FFrontierSpawn S = Terrain.Trees[Index];
	const float* Old = TreeHealth.Find(Index);
	const float Health = (Old ? *Old : MaxTreeHealth(S.Variant, S.Scale)) - Damage;
	const FVector Dir = FVector(PushDir.X, PushDir.Y, 0.0).GetSafeNormal();
	if (Health > 0.f)
	{
		TreeHealth.Add(Index, Health);
		FShake Shake;
		Shake.Tree = Index;
		Shake.Time = 0.f;
		Shake.Dir = Dir;
		for (int32 i = Shakes.Num() - 1; i >= 0; --i) { if (Shakes[i].Tree == Index) { Shakes.RemoveAt(i); } }
		Shakes.Add(Shake);
		return false;
	}

	// ---- Baum faellt: Instanz verstecken, Stumpf setzen, kippenden Baum starten.
	for (int32 i = Shakes.Num() - 1; i >= 0; --i) { if (Shakes[i].Tree == Index) { Shakes.RemoveAt(i); } }
	TreeHealth.Remove(Index);
	HideInstance(TreeComps[S.Variant], TreeInstance[Index]);
	TreeInstance[Index] = INDEX_NONE;
	AddStump(Index);

	const float Height = FFrontierModels::TreeHeight(S.Variant) * S.Scale;
	const FVector Tip = S.Location + Dir * (Height * 0.6f);
	const float Slope = FMath::RadiansToDegrees(FMath::Atan2(Terrain.HeightAt((float)Tip.X, (float)Tip.Y) - (float)S.Location.Z, Height * 0.6f));
	const float FinalAngle = FMath::Clamp(88.f - Slope, 50.f, 115.f);

	if (AFrontierFallingTree* Falling = GetWorld()->SpawnActor<AFrontierFallingTree>(AFrontierFallingTree::StaticClass(), FTransform::Identity))
	{
		Falling->Start(this, Assets->TreeMesh(S.Variant), SpawnTransform(S, -25.f), Dir, Height, FinalAngle);
	}
	PlayAt(this, Assets, FName(TEXT("TreeCreak")), S.Location + FVector(0, 0, 200), 1.f);

	// Stammstuecke sofort im Spielstand anlegen, aber erst nach dem Aufprall zeigen.
	const int32 Logs = FMath::Clamp(FMath::RoundToInt(FFrontierModels::TrunkRadius(S.Variant) * S.Scale / 6.f), 2, 6);
	for (int32 i = 0; i < Logs; ++i)
	{
		FVector At = S.Location + Dir * (150.0 + 125.0 * i) + FVector(-Dir.Y, Dir.X, 0.0) * FMath::FRandRange(-14.f, 14.f);
		At.Z = Terrain.HeightAt((float)At.X, (float)At.Y);
		AddDrop(FName(TEXT("Wood")), 2, At, (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)) + FMath::FRandRange(-7.f, 7.f), 6.f);
	}
	return true;
}

void AFrontierWorld::OnTreeLanded(const FVector& Base, const FVector& Dir, float Height)
{
	const FVector Mid = Base + Dir * (Height * 0.45f);
	const FVector At(Mid.X, Mid.Y, Terrain.HeightAt((float)Mid.X, (float)Mid.Y) + 20.f);
	PlayAt(this, Assets, FName(TEXT("TreeCrash")), At, 1.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector P = Base + Dir * (Height * (0.2f + 0.2f * i));
		AFrontierDebris::Burst(GetWorld(), Assets, FVector(P.X, P.Y, Terrain.HeightAt((float)P.X, (float)P.Y) + 25.f), FVector::UpVector, 14, 330.f, 1.1f, i % 2 ? FLinearColor(0.10f, 0.07f, 0.04f) : FLinearColor(0.06f, 0.11f, 0.03f));
	}
	// Die Stammstuecke dieses Baums aufdecken.
	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		if (DropDelay[i] > 0.f && FVector::Dist2D(Drops[i].Location, Base) < Height) { DropDelay[i] = 0.01f; }
	}
}

bool AFrontierWorld::HitBoulder(int32 Index, float Damage)
{
	if (!BoulderInstance.IsValidIndex(Index) || BoulderInstance[Index] == INDEX_NONE) { return false; }
	const FFrontierSpawn& S = Terrain.Boulders[Index];
	const float* Old = BoulderHealth.Find(Index);
	const float Health = (Old ? *Old : MaxBoulderHealth(S.Scale)) - Damage;
	if (Health > 0.f) { BoulderHealth.Add(Index, Health); return false; }

	BoulderHealth.Remove(Index);
	HideInstance(BoulderComps[S.Variant], BoulderInstance[Index]);
	BoulderInstance[Index] = INDEX_NONE;
	const int32 Piles = FMath::Clamp(FMath::RoundToInt(S.Scale * 3.f), 2, 5);
	for (int32 i = 0; i < Piles; ++i)
	{
		const float A = 2.f * PI * (float)i / (float)Piles;
		FVector At = S.Location + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * 55.f;
		At.Z = Terrain.HeightAt((float)At.X, (float)At.Y);
		AddDrop(FName(TEXT("Stone")), 4, At, FMath::RadiansToDegrees(A));
	}
	AFrontierDebris::Burst(GetWorld(), Assets, S.Location + FVector(0, 0, 50), FVector::UpVector, 30, 380.f, 2.2f, FLinearColor(0.22f, 0.22f, 0.21f));
	return true;
}

// ==================================================================== Dorf

int32 AFrontierWorld::AddPiece(const FFrontierPiece& Piece, float BuildTime)
{
	const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(Piece.Id);
	if (!Def) { return INDEX_NONE; } // Bauteil aus einer neueren Version
	const int32 Index = Pieces.Add(Piece);
	if (Pieces[Index].Storage.Slots.Num() < Def->StorageSlots) { Pieces[Index].Storage.Slots.SetNum(Def->StorageSlots); }
	PieceActors.Add(nullptr);
	SpawnPieceActor(Index, BuildTime);
	MarkGrassDirty(Piece.Location);
	return Index;
}

void AFrontierWorld::SpawnPieceActor(int32 Index, float BuildTime)
{
	const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(Pieces[Index].Id);
	AFrontierBuildingActor* A = GetWorld()->SpawnActor<AFrontierBuildingActor>(AFrontierBuildingActor::StaticClass(), FTransform::Identity);
	if (A && Def) { A->Setup(Assets, *Def, Pieces[Index], BuildTime); }
	PieceActors[Index] = A;
}

void AFrontierWorld::RemovePiece(int32 Index)
{
	if (!Pieces.IsValidIndex(Index)) { return; }
	const FVector At = Pieces[Index].Location;
	if (PieceActors[Index]) { PieceActors[Index]->Destroy(); }
	Pieces.RemoveAt(Index);
	PieceActors.RemoveAt(Index);
	MarkGrassDirty(At);
}

void AFrontierWorld::TogglePiece(int32 Index)
{
	if (!Pieces.IsValidIndex(Index) || !PieceActors[Index]) { return; }
	Pieces[Index].bOpen = !Pieces[Index].bOpen;
	PieceActors[Index]->SetOpen(Pieces[Index].bOpen);
	PlayAt(this, Assets, FName(TEXT("Door")), Pieces[Index].Location + FVector(0, 0, 100), 0.8f, FMath::FRandRange(0.93f, 1.07f));
}

// ==================================================================== Laufend

FVector AFrontierWorld::ViewLocation() const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
	return Cam ? Cam->GetCameraLocation() : FVector::ZeroVector;
}

void AFrontierWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLight(DeltaSeconds);
	const FVector View = ViewLocation();
	UpdateGrass(View, false);

	// Getroffene Baeume wackeln kurz.
	for (int32 i = Shakes.Num() - 1; i >= 0; --i)
	{
		FShake& Shake = Shakes[i];
		Shake.Time += DeltaSeconds;
		const FFrontierSpawn& S = Terrain.Trees[Shake.Tree];
		const bool bDone = Shake.Time > 0.7f || TreeInstance[Shake.Tree] == INDEX_NONE;
		if (TreeInstance[Shake.Tree] != INDEX_NONE)
		{
			FTransform T = SpawnTransform(S, 8.f);
			if (!bDone)
			{
				const float A = 0.006f * FMath::Exp(-5.f * Shake.Time) * FMath::Sin(Shake.Time * 34.f);
				T.SetRotation(FQuat(FVector::CrossProduct(FVector::UpVector, Shake.Dir).GetSafeNormal(), A) * T.GetRotation());
			}
			TreeComps[S.Variant]->UpdateInstanceTransform(TreeInstance[Shake.Tree], T, true, true, true);
		}
		if (bDone) { Shakes.RemoveAt(i); }
	}

	for (int32 i = 0; i < Drops.Num(); ++i)
	{
		if (DropDelay[i] <= 0.f) { continue; }
		DropDelay[i] -= DeltaSeconds;
		if (DropDelay[i] <= 0.f && DropMeshes[i]) { DropMeshes[i]->SetVisibility(true); }
	}

	// Flussrauschen folgt dem naechsten Punkt am Ufer.
	RiverTimer -= DeltaSeconds;
	if (RiverTimer <= 0.f)
	{
		RiverTimer = 0.25f;
		FVector Best(Terrain.RiverX((float)View.Y), View.Y, 40.0);
		for (float DY = -2400.f; DY <= 2400.f; DY += 300.f)
		{
			const FVector P(Terrain.RiverX((float)View.Y + DY), View.Y + DY, 40.0);
			if (FVector::DistSquared2D(P, View) < FVector::DistSquared2D(Best, View)) { Best = P; }
		}
		RiverSound->SetWorldLocation(Best);
	}
}

void AFrontierWorld::UpdateLight(float DeltaSeconds)
{
	// Nachts laeuft die Zeit schneller: rund 17 Minuten Tag, 5 Minuten Nacht.
	const bool bNight = DayTime < 5.f || DayTime > 21.f;
	DayTime = FMath::Fmod(DayTime + DeltaSeconds * 24.f / (DayMinutes * 60.f) * (bNight ? 1.6f : 0.95f), 24.f);

	const float SunAngle = (DayTime - 6.f) / 12.f * PI;              // 6 Uhr Aufgang, 18 Uhr Untergang
	const float Elevation = 52.f * FMath::Sin(SunAngle);
	const float Azimuth = -80.f + (DayTime - 6.f) / 12.f * 160.f;
	Sun->SetWorldRotation(FRotator(-Elevation, Azimuth, 0.f));
	const float DayAmount = FMath::SmoothStep(-4.f, 9.f, Elevation);
	Sun->SetIntensity(10.f * DayAmount);
	Sun->SetVisibility(DayAmount > 0.001f);

	const float NightAmount = 1.f - FMath::SmoothStep(-9.f, 0.f, Elevation);
	Moon->SetWorldRotation(FRotator(-FMath::Clamp(-Elevation, 25.f, 60.f), Azimuth + 40.f, 0.f));
	Moon->SetIntensity(0.55f * NightAmount);
	Moon->SetVisibility(NightAmount > 0.001f);

	DaySound->SetVolumeMultiplier(FMath::Max(0.001f, 0.55f * DayAmount));
	NightSound->SetVolumeMultiplier(FMath::Max(0.001f, 0.5f * (1.f - DayAmount)));
}

FString AFrontierWorld::ClockText() const
{
	const int32 Minutes = FMath::FloorToInt(DayTime * 60.f);
	return FString::Printf(TEXT("%02d:%02d"), Minutes / 60, (Minutes % 60) / 10 * 10);
}

void AFrontierWorld::MarkGrassDirty(const FVector& At)
{
	for (FGrassTile& T : GrassState)
	{
		if (T.X == MAX_int32) { continue; }
		const FVector2D Mid(((float)T.X + 0.5f) * GrassTileSize, ((float)T.Y + 0.5f) * GrassTileSize);
		if (FMath::Abs(Mid.X - At.X) < GrassTileSize && FMath::Abs(Mid.Y - At.Y) < GrassTileSize) { T.bDirty = true; }
	}
}

void AFrontierWorld::UpdateGrass(const FVector& Around, bool bAll)
{
	const int32 Side = GrassRadius * 2 + 1;
	const int32 CX = FMath::FloorToInt((float)Around.X / GrassTileSize), CY = FMath::FloorToInt((float)Around.Y / GrassTileSize);
	int32 BestSlot = INDEX_NONE, BestX = 0, BestY = 0, BestDist = MAX_int32;
	for (int32 DY = -GrassRadius; DY <= GrassRadius; ++DY)
	{
		for (int32 DX = -GrassRadius; DX <= GrassRadius; ++DX)
		{
			const int32 TX = CX + DX, TY = CY + DY;
			// Jede Kachel hat einen festen Platz (Modulo): beim Laufen wird nur der Rand neu gefuellt.
			const int32 Slot = ((TY % Side + Side) % Side) * Side + ((TX % Side + Side) % Side);
			const FGrassTile& T = GrassState[Slot];
			if (T.X == TX && T.Y == TY && !T.bDirty) { continue; }
			if (bAll) { FillGrassTile(Slot, TX, TY); continue; }
			const int32 Dist = DX * DX + DY * DY;
			if (Dist < BestDist) { BestDist = Dist; BestSlot = Slot; BestX = TX; BestY = TY; }
		}
	}
	if (BestSlot != INDEX_NONE) { FillGrassTile(BestSlot, BestX, BestY); } // eine Kachel pro Bild
}

void AFrontierWorld::FillGrassTile(int32 Slot, int32 TX, int32 TY)
{
	FGrassTile& Tile = GrassState[Slot];
	Tile.X = TX;
	Tile.Y = TY;
	Tile.bDirty = false;
	FRandomStream Rng(TX * 73856093 ^ TY * 19349663 ^ Terrain.Seed);
	TArray<FTransform> List;
	const float X0 = (float)TX * GrassTileSize, Y0 = (float)TY * GrassTileSize;
	TArray<const FFrontierPiece*> Near;
	for (const FFrontierPiece& P : Pieces)
	{
		if (FMath::Abs(P.Location.X - X0 - GrassTileSize * 0.5f) < GrassTileSize && FMath::Abs(P.Location.Y - Y0 - GrassTileSize * 0.5f) < GrassTileSize) { Near.Add(&P); }
	}
	for (int32 i = 0; i < 520; ++i)
	{
		const float X = X0 + Rng.FRand() * GrassTileSize, Y = Y0 + Rng.FRand() * GrassTileSize;
		const float Yaw = Rng.FRandRange(0.f, 360.f), Size = Rng.FRandRange(0.6f, 1.25f), Keep = Rng.FRand();
		if (FMath::Abs(X) > FFrontierTerrain::HalfSize - 100.f || FMath::Abs(Y) > FFrontierTerrain::HalfSize - 100.f) { continue; }
		const float Z = Terrain.HeightAt(X, Y);
		if (Z < 45.f) { continue; }
		// Auf Lichtungen dicht, im Wald fleckig.
		const float Patch = FFrontierTerrain::Fbm(X / 900.f, Y / 900.f, Terrain.Seed + 77, 3);
		const float Density = FMath::Max(Terrain.ClearingAt(X, Y), FMath::Clamp((0.60f - Patch) * 4.f, 0.05f, 1.f));
		if (Keep > Density) { continue; }
		bool bBuilt = false;
		for (const FFrontierPiece* P : Near)
		{
			const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(P->Id);
			if (Def && Def->Snap != EFrontierSnap::Fence && FFrontierBuildRules::HitsCircle(*Def, P->Location, P->Yaw, FVector(X, Y, Z), 12.f, 40.f)) { bBuilt = true; break; }
		}
		if (bBuilt) { continue; }
		const FVector N = Terrain.NormalAt(X, Y);
		List.Add(FTransform(FRotationMatrix::MakeFromZX(N, FRotator(0.f, Yaw, 0.f).Vector()).ToQuat(), FVector(X, Y, Z), FVector(Size)));
	}
	GrassTiles[Slot]->ClearInstances();
	GrassTiles[Slot]->AddInstances(List, false, true);
}

void AFrontierWorld::PlayAt(const UObject* Context, const UFrontierAssets* InAssets, FName Sound, const FVector& At, float Volume, float Pitch)
{
	USoundBase* S = InAssets ? InAssets->Sound(Sound) : nullptr;
	if (!S) { return; }
	static TWeakObjectPtr<USoundAttenuation> Shared;
	if (!Shared.IsValid())
	{
		USoundAttenuation* A = NewObject<USoundAttenuation>();
		A->Attenuation.AttenuationShapeExtents = FVector(500.f, 0.f, 0.f);
		A->Attenuation.FalloffDistance = 6000.f;
		A->AddToRoot();
		Shared = A;
	}
	UGameplayStatics::PlaySoundAtLocation(Context, S, At, FRotator::ZeroRotator, Volume, Pitch, 0.f, Shared.Get());
}
