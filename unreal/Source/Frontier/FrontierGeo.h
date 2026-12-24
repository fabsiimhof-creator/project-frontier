#pragma once

#include "CoreMinimal.h"

enum class EFrontierMat : int32
{
	Bark, Birch, Needles, Leaves, Grass, Fern, Rock, Wood, Endgrain, Shingle,
	Skin, Cloth, Rope, Plain, Flame, Water, Ground, GhostOk, GhostBad, Num
};

/** Einfacher Mesh-Baukasten. Erzeugt Dreiecke und einfache Kollisionskoerper ohne externe Dateien. */
struct FFrontierGeo
{
	struct FBoxShape { FVector Center; FVector Half; FVector AxisX; FVector AxisY; };
	struct FCapsuleShape { FVector Center; float Radius; float Length; };

	TArray<FVector3f> Pos;
	TArray<FVector3f> Nor;
	TArray<FVector2f> UV;
	TArray<FLinearColor> Col;
	TArray<int32> Tris[(int32)EFrontierMat::Num];
	TArray<FBoxShape> Boxes;
	TArray<FCapsuleShape> Capsules;

	int32 Vert(const FVector3f& P, const FVector3f& N, const FVector2f& T, const FLinearColor& C);
	/** Reihenfolge der Ecken ist egal: das Dreieck wird passend zur Normalen gedreht. */
	void Tri(EFrontierMat Mat, int32 A, int32 B, int32 C);

	/** Quader mit eigenen Achsen; Holzmaserung laeuft immer entlang der laengsten Kante. */
	void OrientedBox(EFrontierMat Mat, const FVector3f& Center, const FVector3f& Half, const FVector3f& AxisX, const FVector3f& AxisY, const FLinearColor& Tint, bool bCollide = false);
	void Box(EFrontierMat Mat, const FVector3f& Min, const FVector3f& Max, const FLinearColor& Tint, bool bCollide = false);
	/** Flaeche in der XZ-Ebene (konvex), in Y ausgezogen. */
	void PrismXZ(EFrontierMat Mat, const TArray<FVector2f>& Points, float Y0, float Y1, const FLinearColor& Tint);
	/** Rohr entlang eines Pfades. RadiusB erlaubt ovale Querschnitte (B zeigt grob nach Up). */
	void Tube(EFrontierMat Mat, const TArray<FVector3f>& Path, const TArray<float>& RadiusA, const TArray<float>& RadiusB, int32 Sides,
		const FVector3f& Up, const FLinearColor& Tint, float UTile, float VTile, bool bCaps, EFrontierMat CapMat, bool bRoundCaps = false);
	void Log(EFrontierMat Mat, const FVector3f& A, const FVector3f& B, float Radius, const FLinearColor& Tint, int32 Sides = 10);
	/** Unregelmaessiger Klumpen (Stein, Beere, Pilzhut). */
	void Blob(EFrontierMat Mat, const FVector3f& Center, const FVector3f& Radius, float Rough, int32 Seed, int32 Rings, int32 Sides, const FLinearColor& Tint);
	/** Gebogene Blattkarte: startet bei Root, laeuft entlang Dir und haengt um Droop nach unten. */
	void Card(EFrontierMat Mat, const FVector3f& Root, const FVector3f& Dir, const FVector3f& Side, float Length, float Width, float Droop, const FVector3f& Normal, const FLinearColor& Tint, int32 Segments = 2);

	void CollideBox(const FVector& Min, const FVector& Max);
	int32 NumTris() const;
};
