#pragma once

#include "CoreMinimal.h"
#include "FrontierDatabase.h"
#include "FrontierTerrain.h"

enum class EFrontierPlaceError : uint8 { None, NeedsSupport, Overlap, Tree, Slope, Water, Border, Player };

struct FFrontierPlacement
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	bool bSnapped = false;
	EFrontierPlaceError Error = EFrontierPlaceError::None;
};

struct FFrontierPlaceQuery
{
	FVector RayStart = FVector::ZeroVector;
	FVector RayDir = FVector::ForwardVector;
	FVector AimPoint = FVector::ZeroVector;
	/** Vom Spieler gewaehlte Drehung (R / Mausrad). */
	float UserYaw = 0.f;
	FVector PlayerFeet = FVector::ZeroVector;
};

/** Regeln fuer Einrasten und Kollision. Reine Mathematik, ohne Engine-Objekte. */
class FFrontierBuildRules
{
public:
	static FFrontierPlacement Compute(const FFrontierBuildDef& Def, const FFrontierPlaceQuery& Query,
		const TArray<FFrontierPiece>& Pieces, const FFrontierTerrain& Terrain,
		TFunctionRef<bool(const FFrontierBuildDef&, const FVector&, float)> HitsTree);

	/** Ueberschneiden sich zwei Bauteile (mit etwas Toleranz fuer Stossfugen)? */
	static bool Overlaps(const FFrontierBuildDef& A, const FVector& LocA, float YawA,
		const FFrontierBuildDef& B, const FVector& LocB, float YawB);
	/** Steht der Kreis (Baumstamm, Fels) im Bauteil? */
	static bool HitsCircle(const FFrontierBuildDef& Def, const FVector& Loc, float Yaw, const FVector& Center, float Radius, float Height);
	/** Liegt noch etwas auf diesem Bauteil? Dann darf es nicht abgerissen werden. */
	static bool CarriesSomething(int32 Index, const TArray<FFrontierPiece>& Pieces);
	static FString ErrorText(EFrontierPlaceError Error);
};
