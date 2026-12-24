#pragma once

#include "FrontierGeo.h"

/** Alle 3D-Modelle des Spiels. Id -> Geometrie. */
class FFrontierModels
{
public:
	/** Bauteile heissen wie in der Datenbank, Tueren "<Id>.Leaf". Rueckgabe false = unbekannte Id. */
	static bool Make(FName Id, FFrontierGeo& Out);
	static TArray<FName> AllIds();

	static constexpr int32 NumTrees = 7;
	static bool IsConifer(int32 Variant) { return Variant < 3; }
	static bool IsBirch(int32 Variant) { return Variant == 3 || Variant == 4; }
	static float TreeHeight(int32 Variant);
	static float TrunkRadius(int32 Variant);
};
