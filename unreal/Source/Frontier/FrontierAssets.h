#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Engine/DeveloperSettings.h"
#include "FrontierGeo.h"
#include "FrontierAssets.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;
class UTexture2D;

/**
 * Projekteinstellungen -> Spiel -> Frontier Assets.
 * Hier lassen sich fertige Meshes (z. B. Megascans von Fab) eintragen. Sind Listen leer,
 * benutzt das Spiel seine eigenen, im Code erzeugten Modelle.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Frontier Assets"))
class FRONTIER_API UFrontierAssetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return FName(TEXT("Game")); }

	/** Nadelbaeume, Stamm steht im Ursprung. */
	UPROPERTY(Config, EditAnywhere, Category = "Wald")
	TArray<TSoftObjectPtr<UStaticMesh>> ConiferMeshes;

	/** Birken. */
	UPROPERTY(Config, EditAnywhere, Category = "Wald")
	TArray<TSoftObjectPtr<UStaticMesh>> BirchMeshes;

	/** Eichen und andere Laubbaeume. */
	UPROPERTY(Config, EditAnywhere, Category = "Wald")
	TArray<TSoftObjectPtr<UStaticMesh>> OakMeshes;

	UPROPERTY(Config, EditAnywhere, Category = "Wald")
	TArray<TSoftObjectPtr<UStaticMesh>> BoulderMeshes;

	UPROPERTY(Config, EditAnywhere, Category = "Wald")
	TArray<TSoftObjectPtr<UStaticMesh>> GrassMeshes;
};

/** Baut und haelt Meshes, Materialien, Sounds und Icons. */
UCLASS()
class FRONTIER_API UFrontierAssets : public UObject
{
	GENERATED_BODY()

public:
	void Load();
	/** Modell aus FrontierModels.cpp, beim ersten Zugriff erzeugt. */
	UStaticMesh* Mesh(FName Id);
	/** Baum-Mesh: eigenes aus den Projekteinstellungen oder das eingebaute. */
	UStaticMesh* TreeMesh(int32 Variant);
	UStaticMesh* BoulderMesh(int32 Variant);
	UStaticMesh* GrassMesh();
	UMaterialInterface* Material(EFrontierMat Mat) const;
	UMaterialInstanceDynamic* Tinted(EFrontierMat Mat, const FLinearColor& Color);
	/** Name ohne Prefix, z. B. "Chop". Nummerierte Varianten (Chop1..3) werden zufaellig gewaehlt. */
	USoundBase* Sound(FName Name) const;
	UTexture2D* Icon(FName Id);

	/** false = der Editor hat Texturen und Materialien noch nicht importiert. */
	bool bImported = false;

private:
	UStaticMesh* Build(const FFrontierGeo& Geo);

	UPROPERTY() TMap<FName, TObjectPtr<UStaticMesh>> Meshes;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Materials;
	UPROPERTY() TMap<FName, TObjectPtr<USoundBase>> Sounds;
	UPROPERTY() TMap<FName, TObjectPtr<UTexture2D>> Icons;
};
