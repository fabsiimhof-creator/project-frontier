#include "FrontierTerrain.h"

static float Hash01(int32 X, int32 Y, int32 S)
{
	uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u + (uint32)S * 2246822519u;
	H = (H ^ (H >> 13)) * 1274126177u;
	H ^= H >> 16;
	return (float)(H & 0xFFFFFF) / 16777215.f;
}

static float Smooth01(float A, float B, float V)
{
	const float T = FMath::Clamp((V - A) / (B - A), 0.f, 1.f);
	return T * T * (3.f - 2.f * T);
}

float FFrontierTerrain::Noise(float X, float Y, int32 InSeed)
{
	const int32 IX = FMath::FloorToInt(X);
	const int32 IY = FMath::FloorToInt(Y);
	float FX = X - (float)IX;
	float FY = Y - (float)IY;
	FX = FX * FX * (3.f - 2.f * FX);
	FY = FY * FY * (3.f - 2.f * FY);
	const float A = FMath::Lerp(Hash01(IX, IY, InSeed), Hash01(IX + 1, IY, InSeed), FX);
	const float B = FMath::Lerp(Hash01(IX, IY + 1, InSeed), Hash01(IX + 1, IY + 1, InSeed), FX);
	return FMath::Lerp(A, B, FY);
}

float FFrontierTerrain::Fbm(float X, float Y, int32 InSeed, int32 Octaves)
{
	float Sum = 0.f, Amp = 0.5f, Norm = 0.f;
	for (int32 i = 0; i < Octaves; ++i)
	{
		Sum += Noise(X, Y, InSeed + i * 101) * Amp;
		Norm += Amp;
		X = X * 2.03f + 17.3f;
		Y = Y * 2.03f - 9.1f;
		Amp *= 0.5f;
	}
	return Sum / Norm;
}

float FFrontierTerrain::RiverX(float Y) const
{
	const float Phase = (float)(Seed % 97);
	return 6200.f + 1700.f * FMath::Sin(Y / 5200.f + Phase) + 700.f * FMath::Sin(Y / 2100.f + Phase * 1.7f);
}

float FFrontierTerrain::WaterDistance(float X, float Y) const
{
	// Kruemmung naeherungsweise ausgleichen, damit der Fluss in Kurven nicht schmaler wird.
	const float Slope = (RiverX(Y + 100.f) - RiverX(Y - 100.f)) / 200.f;
	float D = FMath::Abs(X - RiverX(Y)) / FMath::Sqrt(1.f + Slope * Slope);
	for (const FVector& P : Ponds)
	{
		const float DX = X - (float)P.X, DY = Y - (float)P.Y;
		D = FMath::Min(D, FMath::Max(0.f, FMath::Sqrt(DX * DX + DY * DY) - (float)P.Z));
	}
	return D;
}

float FFrontierTerrain::ClearingAt(float X, float Y) const
{
	float Best = 0.f;
	for (const FVector& C : Clearings)
	{
		const float DX = X - (float)C.X, DY = Y - (float)C.Y;
		const float Wobble = 0.8f + 0.4f * Noise(X / 700.f, Y / 700.f, Seed + 5);
		Best = FMath::Max(Best, 1.f - Smooth01(0.75f, 1.15f, FMath::Sqrt(DX * DX + DY * DY) / ((float)C.Z * Wobble)));
	}
	return Best;
}

float FFrontierTerrain::RawHeight(float X, float Y) const
{
	const float Hills = Fbm(X / 9000.f, Y / 9000.f, Seed, 3);
	const float Detail = Fbm(X / 1300.f, Y / 1300.f, Seed + 50, 3);
	float H = 190.f + 1500.f * Hills * Hills + 110.f * Detail;

	// Bauplaetze einebnen: um jede Lichtung zur Hoehe ihrer Mitte ueberblenden.
	for (const FVector& C : Clearings)
	{
		const float DX = X - (float)C.X, DY = Y - (float)C.Y;
		const float Flat = 1.f - Smooth01(0.7f, 1.7f, FMath::Sqrt(DX * DX + DY * DY) / (float)C.Z);
		if (Flat > 0.f)
		{
			const float CenterHills = Fbm((float)C.X / 9000.f, (float)C.Y / 9000.f, Seed, 3);
			const float CenterH = 230.f + 1500.f * CenterHills * CenterHills + 35.f * Detail;
			H = FMath::Lerp(H, CenterH, Flat * 0.95f);
		}
	}

	// Flussbett und Teiche eingraben.
	const float W = WaterDistance(X, Y);
	const float Bed = -115.f + 40.f * Detail;
	H = FMath::Lerp(Bed, H, Smooth01(260.f, 1900.f, W));

	// Rand der Karte steigt an und verdeckt das Ende der Welt.
	const float Edge = FMath::Max(FMath::Abs(X), FMath::Abs(Y));
	if (W > 1000.f) { H += 900.f * Smooth01(PlayHalf - 500.f, HalfSize, Edge) * Smooth01(1000.f, 2600.f, W); }
	return H;
}

void FFrontierTerrain::Generate(int32 InSeed)
{
	Seed = FMath::Abs(InSeed) % 1000000;
	FRandomStream Rng(Seed);

	Ponds.Reset();
	Clearings.Reset();
	Ponds.Add(FVector(-9500.f + Rng.FRandRange(-1200.f, 1200.f), 7500.f + Rng.FRandRange(-1200.f, 1200.f), 650.f));
	Ponds.Add(FVector(-5500.f + Rng.FRandRange(-1200.f, 1200.f), -11500.f + Rng.FRandRange(-1200.f, 1200.f), 450.f));
	Clearings.Add(FVector(0.f, 0.f, 2400.f)); // Startlichtung
	for (int32 Try = 0; Try < 200 && Clearings.Num() < 7; ++Try)
	{
		const FVector C(Rng.FRandRange(-16500.f, 16500.f), Rng.FRandRange(-16500.f, 16500.f), Rng.FRandRange(1300.f, 2300.f));
		if (WaterDistance((float)C.X, (float)C.Y) < (float)C.Z + 1800.f) { continue; }
		bool bFree = true;
		for (const FVector& O : Clearings)
		{
			bFree &= FVector2D(O.X - C.X, O.Y - C.Y).Size() > O.Z + C.Z + 2200.f;
		}
		if (bFree) { Clearings.Add(C); }
	}

	const int32 N = GridSize + 1;
	Heights.SetNum(N * N);
	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			Heights[Y * N + X] = RawHeight((float)X * Cell - HalfSize, (float)Y * Cell - HalfSize);
		}
	}
	Scatter();
}

float FFrontierTerrain::HeightAt(float X, float Y) const
{
	const float GX = FMath::Clamp((X + HalfSize) / Cell, 0.f, (float)GridSize - 0.001f);
	const float GY = FMath::Clamp((Y + HalfSize) / Cell, 0.f, (float)GridSize - 0.001f);
	const int32 IX = FMath::FloorToInt(GX);
	const int32 IY = FMath::FloorToInt(GY);
	const float FX = GX - (float)IX;
	const float FY = GY - (float)IY;
	const float H00 = GridHeight(IX, IY), H10 = GridHeight(IX + 1, IY);
	const float H01 = GridHeight(IX, IY + 1), H11 = GridHeight(IX + 1, IY + 1);
	// Diagonale von (1,0) nach (0,1), genau wie im Gelaende-Mesh.
	if (FX + FY <= 1.f) { return H00 + (H10 - H00) * FX + (H01 - H00) * FY; }
	return H11 + (H01 - H11) * (1.f - FX) + (H10 - H11) * (1.f - FY);
}

FVector FFrontierTerrain::NormalAt(float X, float Y) const
{
	const float E = 100.f;
	return FVector(HeightAt(X - E, Y) - HeightAt(X + E, Y), HeightAt(X, Y - E) - HeightAt(X, Y + E), 2.f * E).GetSafeNormal();
}

FColor FFrontierTerrain::GroundColor(int32 IX, int32 IY) const
{
	const float X = (float)IX * Cell - HalfSize;
	const float Y = (float)IY * Cell - HalfSize;
	const float Slope = 1.f - (float)NormalAt(X, Y).Z;
	const float Patch = Fbm(X / 900.f, Y / 900.f, Seed + 77, 3);
	float Dirt = Smooth01(0.42f, 0.62f, Patch) * (1.f - 0.75f * ClearingAt(X, Y));
	const float Rock = Smooth01(0.20f, 0.36f, Slope);
	const float Shore = 1.f - Smooth01(25.f, 130.f, GridHeight(IX, IY));
	Dirt = FMath::Max(Dirt, Shore * 0.5f);
	const float Shade = 0.80f + 0.20f * Fbm(X / 2600.f, Y / 2600.f, Seed + 31, 2);
	auto Byte = [](float V) { return (uint8)FMath::Clamp(FMath::RoundToInt(V * 255.f), 0, 255); };
	return FColor(Byte(Dirt), Byte(Rock), Byte(Shore), Byte(Shade));
}

void FFrontierTerrain::Scatter()
{
	Trees.Reset();
	Boulders.Reset();
	Pickups.Reset();
	Shrubs.Reset();
	FRandomStream Rng(Seed + 1234);

	auto Make = [&](float X, float Y, float Scale, int32 Variant)
	{
		FFrontierSpawn S;
		S.Location = FVector(X, Y, HeightAt(X, Y));
		S.Yaw = Rng.FRandRange(0.f, 360.f);
		S.Scale = Scale;
		S.Variant = Variant;
		return S;
	};
	auto SlopeOk = [&](float X, float Y, float MinZ) { return (float)NormalAt(X, Y).Z > MinZ; };

	// ---- Baeume: verschobenes Raster, damit sie natuerlich, aber nie ineinander stehen.
	const float Step = 720.f;
	const float Range = HalfSize - 400.f;
	for (float GY = -Range; GY < Range; GY += Step)
	{
		for (float GX = -Range; GX < Range; GX += Step)
		{
			const float X = GX + Rng.FRandRange(60.f, Step - 170.f);
			const float Y = GY + Rng.FRandRange(60.f, Step - 170.f);
			const float Roll = Rng.FRand();
			const float ScaleRoll = Rng.FRandRange(0.8f, 1.2f);
			const float Kind = Rng.FRand();
			if (WaterDistance(X, Y) < 1000.f || HeightAt(X, Y) < 60.f || !SlopeOk(X, Y, 0.80f)) { continue; }
			if (ClearingAt(X, Y) > 0.15f) { continue; }
			const float Density = 0.45f + 0.75f * Fbm(X / 3000.f, Y / 3000.f, Seed + 9, 2);
			if (Roll > Density) { continue; }
			// Nadelwald und Laubwald wechseln sich in Zonen ab.
			const float Zone = Fbm(X / 6000.f, Y / 6000.f, Seed + 21, 2);
			int32 Variant;
			if (Kind < FMath::Clamp(1.75f - 2.4f * Zone, 0.12f, 0.92f)) { Variant = Rng.RandRange(0, 2); }
			else { Variant = Rng.FRand() < 0.5f ? Rng.RandRange(3, 4) : Rng.RandRange(5, 6); }
			Trees.Add(Make(X, Y, ScaleRoll, Variant));
		}
	}

	auto NearTree = [&](float X, float Y, float Dist)
	{
		for (const FFrontierSpawn& T : Trees)
		{
			if (FMath::Abs(T.Location.X - X) < Dist && FMath::Abs(T.Location.Y - Y) < Dist) { return true; }
		}
		return false;
	};

	// ---- Grosse Felsen
	for (int32 Try = 0; Try < 1500 && Boulders.Num() < 110; ++Try)
	{
		const float X = Rng.FRandRange(-PlayHalf, PlayHalf), Y = Rng.FRandRange(-PlayHalf, PlayHalf);
		if (ClearingAt(X, Y) > 0.f || WaterDistance(X, Y) < 700.f || NearTree(X, Y, 260.f)) { continue; }
		Boulders.Add(Make(X, Y, Rng.FRandRange(0.7f, 1.5f), Rng.RandRange(0, 2)));
	}

	// ---- Sammelobjekte: rund um den Start garantiert genug fuer die ersten Werkzeuge.
	auto AddPickup = [&](EFrontierPickup Type, float X, float Y)
	{
		if (HeightAt(X, Y) < 30.f || FMath::Abs(X) > PlayHalf || FMath::Abs(Y) > PlayHalf || NearTree(X, Y, 55.f)) { return; }
		for (const FFrontierSpawn& B : Boulders)
		{
			if (FVector2D(B.Location.X - X, B.Location.Y - Y).Size() < 190.f * B.Scale) { return; }
		}
		Pickups.Add(Make(X, Y, Rng.FRandRange(0.85f, 1.2f), (int32)Type));
	};
	const int32 StartCounts[(int32)EFrontierPickup::Num] = { 16, 16, 16, 5, 5, 5 };
	const int32 WorldCounts[(int32)EFrontierPickup::Num] = { 620, 620, 520, 170, 160, 200 };
	for (int32 Type = 0; Type < (int32)EFrontierPickup::Num; ++Type)
	{
		for (int32 i = 0; i < StartCounts[Type]; ++i)
		{
			const float A = Rng.FRandRange(0.f, 2.f * PI), R = Rng.FRandRange(350.f, 2300.f);
			AddPickup((EFrontierPickup)Type, R * FMath::Cos(A), R * FMath::Sin(A));
		}
		for (int32 i = 0; i < WorldCounts[Type]; ++i)
		{
			AddPickup((EFrontierPickup)Type, Rng.FRandRange(-PlayHalf, PlayHalf), Rng.FRandRange(-PlayHalf, PlayHalf));
		}
	}

	// ---- Buesche, Farne und Blumen (nur Dekoration)
	for (int32 i = 0; i < 5200; ++i)
	{
		const float X = Rng.FRandRange(-PlayHalf - 1500.f, PlayHalf + 1500.f), Y = Rng.FRandRange(-PlayHalf - 1500.f, PlayHalf + 1500.f);
		if (HeightAt(X, Y) < 45.f) { continue; }
		const float Clear = ClearingAt(X, Y);
		const float Roll = Rng.FRand();
		const int32 Variant = Clear > 0.3f ? 2 : (Roll < 0.22f ? 0 : (Roll < 0.85f ? 1 : 2));
		if (NearTree(X, Y, 70.f)) { continue; }
		Shrubs.Add(Make(X, Y, Rng.FRandRange(0.7f, 1.3f), Variant));
	}
}
