#pragma once

#include "CoreMinimal.h"

/** Ein Baum, Fels oder Sammelobjekt in der erzeugten Welt. Der Index im Array ist die Speicher-ID. */
struct FFrontierSpawn
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	float Scale = 1.f;
	int32 Variant = 0;
};

/** Berechnet Gelaende und Verteilung. Gleicher Seed = exakt gleiche Welt. */
class FFrontierTerrain
{
public:
	static constexpr float Cell = 200.f;
	static constexpr int32 GridSize = 240;             // Zellen pro Kante, 480 m
	static constexpr float HalfSize = Cell * GridSize * 0.5f;
	static constexpr float PlayHalf = 20000.f;         // begehbarer Bereich: 400 x 400 m
	static constexpr float WaterZ = 0.f;

	void Generate(int32 InSeed);

	/** Hoehe exakt auf der gerenderten Dreiecksflaeche. */
	float HeightAt(float X, float Y) const;
	FVector NormalAt(float X, float Y) const;
	float GridHeight(int32 IX, int32 IY) const { return Heights[IY * (GridSize + 1) + IX]; }
	float RiverX(float Y) const;
	/** Abstand zum naechsten Gewaesser (Mitte), in cm. */
	float WaterDistance(float X, float Y) const;
	/** 0..1, 1 = mitten auf einer Lichtung. */
	float ClearingAt(float X, float Y) const;
	/** R = Waldboden/Erde, G = Fels, B = Ufer, A = Schattierung. */
	FColor GroundColor(int32 IX, int32 IY) const;

	int32 Seed = 0;
	TArray<FVector> Clearings;     // XY = Mitte, Z = Radius
	TArray<FVector> Ponds;         // XY = Mitte, Z = Radius

	TArray<FFrontierSpawn> Trees;      // Variant 0-2 Fichte, 3-4 Birke, 5-6 Eiche
	TArray<FFrontierSpawn> Boulders;
	TArray<FFrontierSpawn> Pickups;    // Variant = EFrontierPickup
	TArray<FFrontierSpawn> Shrubs;     // Variant 0 Busch, 1 Farn, 2 Blume

	static float Noise(float X, float Y, int32 InSeed);
	static float Fbm(float X, float Y, int32 InSeed, int32 Octaves);

private:
	float RawHeight(float X, float Y) const;
	void Scatter();
	TArray<float> Heights;
};

enum class EFrontierPickup : int32 { Branch, Stone, Fiber, Berry, Mushroom, Pinecone, Num };
