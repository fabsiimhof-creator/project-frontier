#pragma once

#include "CoreMinimal.h"
#include "FrontierTypes.generated.h"

/** Ein Stapel im Inventar. Count == 0 bedeutet: Platz ist leer. */
USTRUCT()
struct FFrontierStack
{
	GENERATED_BODY()

	UPROPERTY() FName Item;
	UPROPERTY() int32 Count = 0;

	bool IsEmpty() const { return Count <= 0; }
};

/** Inventar mit festen Plaetzen. Wird fuer den Spieler und fuer Lagerhaeuser benutzt. */
USTRUCT()
struct FFrontierInventory
{
	GENERATED_BODY()

	UPROPERTY() TArray<FFrontierStack> Slots;

	void Init(int32 NumSlots);
	int32 CountOf(FName Item) const;
	/** Legt Gegenstaende ab. Rueckgabe: Menge, die NICHT mehr hineingepasst hat. */
	int32 Add(FName Item, int32 Count);
	bool CanFit(FName Item, int32 Count) const;
	/** Entfernt genau Count Stueck oder gar nichts. */
	bool Remove(FName Item, int32 Count);
	/** Verschiebt, stapelt oder tauscht zwei Plaetze (auch zwischen zwei Inventaren). */
	static void MoveSlot(FFrontierInventory& From, int32 FromIndex, FFrontierInventory& To, int32 ToIndex);
};

/** Level, XP und Freischaltungen. */
USTRUCT()
struct FFrontierProgress
{
	GENERATED_BODY()

	UPROPERTY() int32 Level = 1;
	UPROPERTY() int32 XP = 0;
	UPROPERTY() TArray<FName> Unlocked;
	/** Zaehler fuer Ziele, z. B. "Gather.Wood", "Fell", "Build.Foundation". */
	UPROPERTY() TMap<FName, int32> Counters;

	static int32 XPForNext(int32 InLevel);
	/** Rueckgabe: Anzahl gewonnener Level. NewUnlocks enthaelt neue Rezepte und Bauteile. */
	int32 AddXP(int32 Amount, TArray<FName>& NewUnlocks);
	/** Schaltet alles bis zum aktuellen Level frei. */
	void RefreshUnlocks(TArray<FName>& NewUnlocks);
	bool IsUnlocked(FName Id) const { return Unlocked.Contains(Id); }
	void Count(FName Key, int32 Amount = 1) { Counters.FindOrAdd(Key) += Amount; }
	int32 GetCount(FName Key) const { const int32* Found = Counters.Find(Key); return Found ? *Found : 0; }
};

/** Ein gebautes Objekt, so wie es gespeichert wird. */
USTRUCT()
struct FFrontierPiece
{
	GENERATED_BODY()

	UPROPERTY() FName Id;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
	UPROPERTY() bool bOpen = false;
	UPROPERTY() FFrontierInventory Storage;
};

/** Gegenstand, der in der Welt liegt (z. B. Stammstuecke eines gefaellten Baums). */
USTRUCT()
struct FFrontierDrop
{
	GENERATED_BODY()

	UPROPERTY() FName Item;
	UPROPERTY() int32 Count = 0;
	UPROPERTY() FVector Location = FVector::ZeroVector;
	UPROPERTY() float Yaw = 0.f;
};

struct FFrontierCost
{
	FName Item;
	int32 Count = 0;
};
