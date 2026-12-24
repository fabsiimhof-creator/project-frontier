#include "FrontierAssets.h"
#include "Frontier.h"
#include "FrontierModels.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "StaticMeshAttributes.h"

namespace
{
	struct FMatInfo { const TCHAR* Name; FLinearColor Fallback; };

	/** Reihenfolge wie EFrontierMat. */
	const FMatInfo& MatInfo(int32 Index)
	{
		static const FMatInfo Infos[(int32)EFrontierMat::Num] = {
			{ TEXT("M_Bark"), FLinearColor(0.09f, 0.055f, 0.035f) },
			{ TEXT("M_Birch"), FLinearColor(0.55f, 0.53f, 0.48f) },
			{ TEXT("M_Needles"), FLinearColor(0.025f, 0.065f, 0.02f) },
			{ TEXT("M_Leaves"), FLinearColor(0.06f, 0.13f, 0.025f) },
			{ TEXT("M_Grass"), FLinearColor(0.07f, 0.14f, 0.03f) },
			{ TEXT("M_Fern"), FLinearColor(0.05f, 0.12f, 0.025f) },
			{ TEXT("M_Rock"), FLinearColor(0.20f, 0.20f, 0.19f) },
			{ TEXT("M_Wood"), FLinearColor(0.26f, 0.15f, 0.075f) },
			{ TEXT("M_Endgrain"), FLinearColor(0.42f, 0.27f, 0.14f) },
			{ TEXT("M_Shingle"), FLinearColor(0.13f, 0.085f, 0.055f) },
			{ TEXT("M_Skin"), FLinearColor(0.50f, 0.27f, 0.18f) },
			{ TEXT("M_Cloth"), FLinearColor(0.10f, 0.09f, 0.06f) },
			{ TEXT("M_Rope"), FLinearColor(0.34f, 0.25f, 0.13f) },
			{ TEXT("M_Plain"), FLinearColor(0.35f, 0.25f, 0.18f) },
			{ TEXT("M_Flame"), FLinearColor(1.0f, 0.32f, 0.03f) },
			{ TEXT("M_Water"), FLinearColor(0.02f, 0.06f, 0.07f) },
			{ TEXT("M_Ground"), FLinearColor(0.07f, 0.08f, 0.03f) },
			{ TEXT("M_GhostOk"), FLinearColor(0.10f, 0.75f, 0.20f) },
			{ TEXT("M_GhostBad"), FLinearColor(0.85f, 0.08f, 0.05f) },
		};
		return Infos[Index];
	}

	/** Laedt ein Asset nur, wenn es existiert (vermeidet Warnungen vor dem ersten Import). */
	template <typename T>
	T* LoadIfExists(const FString& Folder, const FString& Name)
	{
		const FString Package = FString::Printf(TEXT("/Game/Frontier/%s/%s"), *Folder, *Name);
		if (!FPackageName::DoesPackageExist(Package)) { return nullptr; }
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s.%s"), *Package, *Name));
	}

	UStaticMesh* PickOverride(const TArray<TSoftObjectPtr<UStaticMesh>>& List, int32 Index)
	{
		return List.Num() > 0 ? List[Index % List.Num()].LoadSynchronous() : nullptr;
	}
}

void UFrontierAssets::Load()
{
	UMaterialInterface* Basic = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	bImported = true;
	Materials.Reset();
	for (int32 i = 0; i < (int32)EFrontierMat::Num; ++i)
	{
		UMaterialInterface* M = LoadIfExists<UMaterialInterface>(TEXT("Materials"), MatInfo(i).Name);
		if (!M)
		{
			// Notloesung ohne Import: einfarbig, aber spielbar.
			bImported = false;
			UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Basic, this);
			if (Dyn) { Dyn->SetVectorParameterValue(FName(TEXT("Color")), MatInfo(i).Fallback); }
			M = Dyn;
		}
		Materials.Add(M);
	}
	if (!bImported)
	{
		UE_LOG(LogFrontier, Warning, TEXT("Texturen/Materialien fehlen. Projekt einmal im Editor oeffnen, der Import laeuft dann automatisch."));
	}

	const TCHAR* SoundNames[] = {
		TEXT("Chop1"), TEXT("Chop2"), TEXT("Chop3"), TEXT("Rock1"), TEXT("Rock2"), TEXT("Swing"),
		TEXT("TreeCreak"), TEXT("TreeCrash"), TEXT("Pickup"), TEXT("Eat"), TEXT("Craft"), TEXT("LevelUp"), TEXT("Error"), TEXT("Click"),
		TEXT("Hammer1"), TEXT("Hammer2"), TEXT("Hammer3"), TEXT("Door"), TEXT("Dismantle"),
		TEXT("Step1"), TEXT("Step2"), TEXT("Step3"), TEXT("Step4"), TEXT("WoodStep1"), TEXT("WoodStep2"), TEXT("Splash1"), TEXT("Splash2"),
		TEXT("ForestDay"), TEXT("ForestNight"), TEXT("River"), TEXT("Fire") };
	for (const TCHAR* Name : SoundNames)
	{
		if (USoundWave* Wave = LoadIfExists<USoundWave>(TEXT("Audio"), FString(TEXT("S_")) + Name))
		{
			const FString N(Name);
			Wave->bLooping = N == TEXT("ForestDay") || N == TEXT("ForestNight") || N == TEXT("River") || N == TEXT("Fire");
			Sounds.Add(FName(Name), Wave);
		}
	}
}

UMaterialInterface* UFrontierAssets::Material(EFrontierMat Mat) const
{
	return Materials.IsValidIndex((int32)Mat) ? Materials[(int32)Mat].Get() : nullptr;
}

UMaterialInstanceDynamic* UFrontierAssets::Tinted(EFrontierMat Mat, const FLinearColor& Color)
{
	UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Material(Mat), this);
	if (Dyn)
	{
		Dyn->SetVectorParameterValue(FName(TEXT("Tint")), Color);  // eigene Materialien
		Dyn->SetVectorParameterValue(FName(TEXT("Color")), Color); // Notloesung
	}
	return Dyn;
}

USoundBase* UFrontierAssets::Sound(FName Name) const
{
	if (const TObjectPtr<USoundBase>* Found = Sounds.Find(Name)) { return Found->Get(); }
	TArray<USoundBase*> Options;
	for (int32 i = 1; i <= 4; ++i)
	{
		const FName Numbered(*FString::Printf(TEXT("%s%d"), *Name.ToString(), i));
		if (const TObjectPtr<USoundBase>* Found = Sounds.Find(Numbered)) { Options.Add(Found->Get()); }
	}
	return Options.Num() > 0 ? Options[FMath::RandRange(0, Options.Num() - 1)] : nullptr;
}

UTexture2D* UFrontierAssets::Icon(FName Id)
{
	if (const TObjectPtr<UTexture2D>* Found = Icons.Find(Id)) { return Found->Get(); }
	UTexture2D* Tex = LoadIfExists<UTexture2D>(TEXT("Icons"), FString(TEXT("T_Icon_")) + Id.ToString());
	Icons.Add(Id, Tex);
	return Tex;
}

UStaticMesh* UFrontierAssets::TreeMesh(int32 Variant)
{
	const UFrontierAssetSettings* Settings = GetDefault<UFrontierAssetSettings>();
	UStaticMesh* Override = nullptr;
	if (FFrontierModels::IsConifer(Variant)) { Override = PickOverride(Settings->ConiferMeshes, Variant); }
	else if (FFrontierModels::IsBirch(Variant)) { Override = PickOverride(Settings->BirchMeshes, Variant - 3); }
	else { Override = PickOverride(Settings->OakMeshes, Variant - 5); }
	return Override ? Override : Mesh(FName(*FString::Printf(TEXT("Tree%d"), Variant)));
}

UStaticMesh* UFrontierAssets::BoulderMesh(int32 Variant)
{
	UStaticMesh* Override = PickOverride(GetDefault<UFrontierAssetSettings>()->BoulderMeshes, Variant);
	return Override ? Override : Mesh(FName(*FString::Printf(TEXT("Boulder%d"), Variant)));
}

UStaticMesh* UFrontierAssets::GrassMesh()
{
	UStaticMesh* Override = PickOverride(GetDefault<UFrontierAssetSettings>()->GrassMeshes, 0);
	return Override ? Override : Mesh(FName(TEXT("Grass")));
}

UStaticMesh* UFrontierAssets::Mesh(FName Id)
{
	if (const TObjectPtr<UStaticMesh>* Found = Meshes.Find(Id)) { return Found->Get(); }
	FFrontierGeo Geo;
	UStaticMesh* Result = nullptr;
	if (FFrontierModels::Make(Id, Geo)) { Result = Build(Geo); }
	else { UE_LOG(LogFrontier, Error, TEXT("Kein Modell fuer '%s'"), *Id.ToString()); }
	Meshes.Add(Id, Result);
	return Result;
}

UStaticMesh* UFrontierAssets::Build(const FFrontierGeo& Geo)
{
	FMeshDescription Desc;
	FStaticMeshAttributes Attributes(Desc);
	Attributes.Register();
	TVertexAttributesRef<FVector3f> Positions = Attributes.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attributes.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector3f> Tangents = Attributes.GetVertexInstanceTangents();
	TVertexInstanceAttributesRef<float> Signs = Attributes.GetVertexInstanceBinormalSigns();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attributes.GetVertexInstanceColors();
	TVertexInstanceAttributesRef<FVector2f> UVs = Attributes.GetVertexInstanceUVs();
	TPolygonGroupAttributesRef<FName> SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();

	const int32 NumVerts = Geo.Pos.Num();

	// Tangenten aus den UVs, damit Normal-Maps richtig beleuchtet werden.
	TArray<FVector3f> TanU, TanV;
	TanU.Init(FVector3f::ZeroVector, NumVerts);
	TanV.Init(FVector3f::ZeroVector, NumVerts);
	for (const TArray<int32>& Tris : Geo.Tris)
	{
		for (int32 t = 0; t + 2 < Tris.Num(); t += 3)
		{
			const int32 A = Tris[t], B = Tris[t + 1], C = Tris[t + 2];
			const FVector3f E1 = Geo.Pos[B] - Geo.Pos[A], E2 = Geo.Pos[C] - Geo.Pos[A];
			const FVector2f D1 = Geo.UV[B] - Geo.UV[A], D2 = Geo.UV[C] - Geo.UV[A];
			const float Det = D1.X * D2.Y - D2.X * D1.Y;
			if (FMath::Abs(Det) < 1.e-9f) { continue; }
			const FVector3f U = (E1 * D2.Y - E2 * D1.Y) * (1.f / Det);
			const FVector3f V = (E2 * D1.X - E1 * D2.X) * (1.f / Det);
			for (const int32 I : { A, B, C }) { TanU[I] += U; TanV[I] += V; }
		}
	}

	UStaticMesh* Result = NewObject<UStaticMesh>(this);
	TArray<FVertexInstanceID> Instances;
	Instances.Reserve(NumVerts);
	for (int32 i = 0; i < NumVerts; ++i)
	{
		const FVertexID V = Desc.CreateVertex();
		Positions[V] = Geo.Pos[i];
		const FVertexInstanceID I = Desc.CreateVertexInstance(V);
		const FVector3f N = Geo.Nor[i];
		FVector3f T = TanU[i] - N * FVector3f::DotProduct(N, TanU[i]);
		if (T.SizeSquared() < 1.e-8f) { T = FVector3f::CrossProduct(N, FMath::Abs(N.Z) > 0.9f ? FVector3f(0, 1, 0) : FVector3f(0, 0, 1)); }
		T = T.GetSafeNormal();
		Normals[I] = N;
		Tangents[I] = T;
		Signs[I] = FVector3f::DotProduct(FVector3f::CrossProduct(N, T), TanV[i]) < 0.f ? -1.f : 1.f;
		Colors[I] = FVector4f(Geo.Col[i].R, Geo.Col[i].G, Geo.Col[i].B, Geo.Col[i].A);
		UVs.Set(I, 0, Geo.UV[i]);
		Instances.Add(I);
	}

	for (int32 m = 0; m < (int32)EFrontierMat::Num; ++m)
	{
		const TArray<int32>& Tris = Geo.Tris[m];
		if (Tris.Num() == 0) { continue; }
		const FName Slot(MatInfo(m).Name);
		const FPolygonGroupID Group = Desc.CreatePolygonGroup();
		SlotNames[Group] = Slot;
		FStaticMaterial SlotMaterial(Material((EFrontierMat)m), Slot);
#if WITH_EDITORONLY_DATA
		SlotMaterial.ImportedMaterialSlotName = Slot;
#endif
		Result->GetStaticMaterials().Add(SlotMaterial);
		for (int32 t = 0; t + 2 < Tris.Num(); t += 3)
		{
			TArray<FVertexInstanceID> Corners;
			Corners.Add(Instances[Tris[t]]);
			Corners.Add(Instances[Tris[t + 1]]);
			Corners.Add(Instances[Tris[t + 2]]);
			Desc.CreateTriangle(Group, Corners);
		}
	}

	UStaticMesh::FBuildMeshDescriptionsParams Params;
	Params.bBuildSimpleCollision = false;
	Params.bFastBuild = true; // Pflicht im fertig gepackten Spiel
	TArray<const FMeshDescription*> Descs;
	Descs.Add(&Desc);
	Result->NeverStream = true;
	Result->BuildFromMeshDescriptions(Descs, Params);

	// Einfache Kollisionskoerper: braucht kein "Cooking" und ist schnell.
	Result->CreateBodySetup();
	if (UBodySetup* Body = Result->GetBodySetup())
	{
		Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
		for (const FFrontierGeo::FBoxShape& B : Geo.Boxes)
		{
			FKBoxElem Elem((float)B.Half.X * 2.f, (float)B.Half.Y * 2.f, (float)B.Half.Z * 2.f);
			Elem.Center = B.Center;
			Elem.Rotation = FRotationMatrix::MakeFromXY(B.AxisX, B.AxisY).Rotator();
			Body->AggGeom.BoxElems.Add(Elem);
		}
		for (const FFrontierGeo::FCapsuleShape& C : Geo.Capsules)
		{
			FKSphylElem Elem(C.Radius, C.Length);
			Elem.Center = C.Center;
			Body->AggGeom.SphylElems.Add(Elem);
		}
		Body->InvalidatePhysicsData();
		Body->CreatePhysicsMeshes();
	}
	return Result;
}
