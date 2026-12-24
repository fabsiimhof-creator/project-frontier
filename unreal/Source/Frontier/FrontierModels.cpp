#include "FrontierModels.h"
#include "FrontierTerrain.h"

typedef FVector3f V3;
typedef FVector2f V2;
typedef EFrontierMat EM;

namespace
{
	const FLinearColor White(1.f, 1.f, 1.f, 1.f);

	FLinearColor Shade(FRandomStream& R, float Min, float Max)
	{
		const float V = R.FRandRange(Min, Max);
		return FLinearColor(V, V * R.FRandRange(0.95f, 1.f), V * R.FRandRange(0.88f, 0.98f), 1.f);
	}

	// ------------------------------------------------------------ Baeume

	void Conifer(FFrontierGeo& G, int32 Variant)
	{
		FRandomStream R(100 + Variant);
		const float H = FFrontierModels::TreeHeight(Variant);
		const float Rad = FFrontierModels::TrunkRadius(Variant);
		TArray<V3> Path; TArray<float> Rs;
		const float BendX = R.FRandRange(-25.f, 25.f), BendY = R.FRandRange(-25.f, 25.f);
		auto Center = [&](float Z) { const float T = Z / H; return V3(BendX * FMath::Sin(T * 3.f), BendY * FMath::Sin(T * 2.4f), Z); };
		for (int32 i = 0; i <= 8; ++i)
		{
			const float T = (float)i / 8.f;
			Path.Add(Center(i == 0 ? -40.f : T * H));
			Rs.Add(i == 0 ? Rad * 1.45f : FMath::Max(1.5f, Rad * (1.f - 0.95f * T)));
		}
		G.Tube(EM::Bark, Path, Rs, Rs, 9, V3(1, 0, 0), White, 2.f, 0.45f, false, EM::Endgrain);

		// Tote Aeste unten
		for (int32 i = 0; i < 7; ++i)
		{
			const float Z = R.FRandRange(160.f, 330.f), A = R.FRandRange(0.f, 6.28f);
			const V3 D(FMath::Cos(A), FMath::Sin(A), R.FRandRange(-0.1f, 0.25f));
			const TArray<V3> P = { Center(Z), Center(Z) + D * R.FRandRange(45.f, 110.f) };
			const TArray<float> Q = { 2.2f, 0.6f };
			G.Tube(EM::Bark, P, Q, Q, 4, V3(0, 0, 1), White, 1.f, 1.f, false, EM::Bark);
		}
		const float Start = 260.f + 50.f * Variant;
		float Z = Start, Spin = 0.f;
		while (Z < H - 40.f)
		{
			const float T = (Z - Start) / (H - Start);
			const float Len = FMath::Lerp(400.f - 25.f * Variant, 45.f, FMath::Pow(T, 0.9f)) * R.FRandRange(0.88f, 1.1f);
			const int32 Num = T < 0.75f ? 8 : 6;
			Spin += 1.13f;
			for (int32 i = 0; i < Num; ++i)
			{
				const float A = Spin + 6.2832f * ((float)i + R.FRandRange(-0.22f, 0.22f)) / (float)Num;
				const V3 Out(FMath::Cos(A), FMath::Sin(A), 0.f);
				const V3 Side(-Out.Y, Out.X, 0.f);
				const V3 Dir = (Out + V3(0, 0, FMath::Lerp(-0.08f, 0.55f, T))).GetSafeNormal();
				const float L = Len * R.FRandRange(0.8f, 1.12f);
				const FLinearColor Tint = Shade(R, 0.72f, 1.f);
				const V3 Root = Center(FMath::Min(Z + R.FRandRange(-38.f, 38.f), H - 20.f));
				const V3 N = (Out * 0.55f + V3(0, 0, 0.85f)).GetSafeNormal();
				G.Card(EM::Needles, Root, Dir, (Side + V3(0, 0, 0.35f)).GetSafeNormal(), L, L * 0.72f, L * R.FRandRange(0.16f, 0.36f), N, Tint);
				G.Card(EM::Needles, Root, Dir, (Side - V3(0, 0, 0.45f)).GetSafeNormal(), L * 0.93f, L * 0.62f, L * R.FRandRange(0.28f, 0.44f), N, Tint);
			}
			Z += FMath::Lerp(62.f, 34.f, T);
		}
		for (int32 i = 0; i < 3; ++i)
		{
			const float A = 1.05f * (float)i;
			G.Card(EM::Needles, Center(H - 75.f), V3(0, 0, 1), V3(FMath::Cos(A), FMath::Sin(A), 0), 110.f, 50.f, 0.f, V3(0, 0, 1), White);
		}
		FFrontierGeo::FCapsuleShape C;
		C.Center = FVector(0, 0, 250); C.Radius = Rad; C.Length = 600.f;
		G.Capsules.Add(C);
	}

	void Deciduous(FFrontierGeo& G, int32 Variant)
	{
		FRandomStream R(300 + Variant * 7);
		const bool bBirch = FFrontierModels::IsBirch(Variant);
		const EM Bark = bBirch ? EM::Birch : EM::Bark;
		const float H = FFrontierModels::TreeHeight(Variant);
		const float Rad = FFrontierModels::TrunkRadius(Variant);
		const float Top = H * (bBirch ? 0.93f : 0.72f);
		const float BendX = R.FRandRange(-45.f, 45.f), BendY = R.FRandRange(-45.f, 45.f);
		auto Center = [&](float Z) { const float T = Z / H; return V3(BendX * FMath::Sin(T * 3.4f), BendY * FMath::Sin(T * 2.7f), Z); };
		TArray<V3> Path; TArray<float> Rs;
		for (int32 i = 0; i <= 8; ++i)
		{
			const float T = (float)i / 8.f;
			Path.Add(Center(i == 0 ? -40.f : T * Top));
			Rs.Add(i == 0 ? Rad * 1.5f : FMath::Max(2.f, Rad * (1.f - 0.88f * T)));
		}
		G.Tube(Bark, Path, Rs, Rs, 10, V3(1, 0, 0), White, 2.f, 0.4f, false, EM::Endgrain);

		const V3 CrownMid(0, 0, H * (bBirch ? 0.62f : 0.66f));
		auto Leaves = [&](const V3& P, float Size, int32 Count)
		{
			for (int32 i = 0; i < Count; ++i)
			{
				const float A = R.FRandRange(0.f, 6.28f);
				const V3 D = V3(FMath::Cos(A), FMath::Sin(A), R.FRandRange(-0.35f, 0.7f)).GetSafeNormal();
				const V3 Side = FVector3f::CrossProduct(D, V3(R.FRandRange(-0.6f, 0.6f), R.FRandRange(-0.6f, 0.6f), 1.f)).GetSafeNormal();
				const V3 Root = P - D * (Size * 0.32f) + V3(R.FRandRange(-22.f, 22.f), R.FRandRange(-22.f, 22.f), R.FRandRange(-22.f, 22.f));
				const V3 N = ((P - CrownMid).GetSafeNormal() + V3(0, 0, 0.45f)).GetSafeNormal();
				FLinearColor Tint = Shade(R, 0.70f, 1.f);
				if (bBirch) { Tint.R *= 1.15f; Tint.G *= 1.12f; }
				G.Card(EM::Leaves, Root, D, Side, Size, Size * 0.95f, bBirch ? Size * 0.35f : Size * 0.12f, N, Tint);
			}
		};
		const int32 Main = bBirch ? 24 : 15;
		for (int32 i = 0; i < Main; ++i)
		{
			const float T = ((float)i + 0.5f) / (float)Main;
			const float Z = FMath::Lerp(H * (bBirch ? 0.30f : 0.28f), Top * 0.97f, T);
			const float A = (float)i * 2.4f + R.FRandRange(-0.3f, 0.3f);
			const float Reach = (bBirch ? 200.f : 370.f) * (bBirch ? 1.05f - 0.75f * T : FMath::Sin(0.75f + T * 1.7f)) * R.FRandRange(0.85f, 1.15f);
			const V3 Out(FMath::Cos(A), FMath::Sin(A), 0.f);
			const V3 P0 = Center(Z);
			const V3 P1 = P0 + Out * (Reach * 0.5f) + V3(0, 0, Reach * (bBirch ? 0.38f : 0.28f));
			const V3 P2 = P0 + Out * Reach + V3(0, 0, Reach * (bBirch ? 0.45f : 0.62f));
			const float BR = Rad * (0.36f - 0.2f * T);
			const TArray<V3> P = { P0, P1, P2 };
			const TArray<float> Q = { BR, BR * 0.6f, 1.2f };
			G.Tube(Bark, P, Q, Q, 5, V3(0.1f, 0.05f, 1), White, 1.f, 0.5f, false, Bark);
			const float S = bBirch ? 125.f : 175.f;
			Leaves(P2, S, bBirch ? 6 : 8);
			Leaves((P1 + P2) * 0.5f, S * 0.95f, bBirch ? 4 : 6);
			for (int32 k = 0; k < (bBirch ? 1 : 2); ++k)
			{
				const float SA = A + (k == 0 ? 0.75f : -0.75f);
				const V3 Tip = P1 + V3(FMath::Cos(SA), FMath::Sin(SA), 0.45f) * (Reach * 0.55f);
				const TArray<V3> SP = { P1, Tip };
				const TArray<float> SQ = { BR * 0.45f, 0.9f };
				G.Tube(Bark, SP, SQ, SQ, 4, V3(0.1f, 0.05f, 1), White, 1.f, 0.5f, false, Bark);
				Leaves(Tip, S, bBirch ? 5 : 7);
			}
		}
		Leaves(Center(Top), bBirch ? 120.f : 190.f, 10);
		FFrontierGeo::FCapsuleShape C;
		C.Center = FVector(0, 0, 250); C.Radius = Rad; C.Length = 600.f;
		G.Capsules.Add(C);
	}

	// ------------------------------------------------------------ Holzbau

	/** Waagerechte Bohlenwand in der XZ-Ebene mit optionaler Oeffnung. */
	void PlankWall(FFrontierGeo& G, float X0, float X1, float Z0, float Z1, float Y, float Thick, float OX0, float OX1, float OZ0, float OZ1, int32 Seed)
	{
		FRandomStream R(Seed);
		const int32 Rows = FMath::Max(1, FMath::RoundToInt((Z1 - Z0) / 25.f));
		const float RowH = (Z1 - Z0) / (float)Rows;
		const bool bOpening = OX1 > OX0;
		for (int32 r = 0; r < Rows; ++r)
		{
			const float A = Z0 + RowH * (float)r, B = A + RowH - 0.6f;
			const float Off = R.FRandRange(-1.1f, 1.1f);
			const FLinearColor Tint = Shade(R, 0.70f, 1.f);
			auto Board = [&](float BX0, float BX1, float BZ0, float BZ1)
			{
				if (BX1 - BX0 < 1.f || BZ1 - BZ0 < 1.f) { return; }
				G.Box(EM::Wood, V3(BX0, Y - Thick + Off, BZ0), V3(BX1, Y + Thick + Off, BZ1), Tint);
			};
			if (!bOpening || B <= OZ0 || A >= OZ1) { Board(X0, X1, A, B); }
			else
			{
				Board(X0, OX0, A, B);
				Board(OX1, X1, A, B);
				if (A < OZ0) { Board(OX0, OX1, A, OZ0); }
				if (B > OZ1) { Board(OX0, OX1, OZ1, B); }
			}
		}
		// Kollision
		if (!bOpening) { G.CollideBox(FVector(X0, Y - 8, Z0), FVector(X1, Y + 8, Z1)); return; }
		G.CollideBox(FVector(X0, Y - 8, Z0), FVector(OX0, Y + 8, Z1));
		G.CollideBox(FVector(OX1, Y - 8, Z0), FVector(X1, Y + 8, Z1));
		if (OZ0 > Z0 + 1.f) { G.CollideBox(FVector(OX0, Y - 8, Z0), FVector(OX1, Y + 8, OZ0)); }
		if (OZ1 < Z1 - 1.f) { G.CollideBox(FVector(OX0, Y - 8, OZ1), FVector(OX1, Y + 8, Z1)); }
	}

	void Post(FFrontierGeo& G, float X, float Y, float Z0, float Z1, float Half, FRandomStream& R)
	{
		G.Box(EM::Wood, V3(X - Half, Y - Half, Z0), V3(X + Half, Y + Half, Z1), Shade(R, 0.55f, 0.72f));
	}

	/** Dreht alles, was seit den Marken hinzugefuegt wurde, um 90 Grad um Z (X -> Y). */
	struct FMark { int32 V, B; };
	FMark Mark(const FFrontierGeo& G) { FMark M; M.V = G.Pos.Num(); M.B = G.Boxes.Num(); return M; }
	void Turn90(FFrontierGeo& G, const FMark& M)
	{
		for (int32 i = M.V; i < G.Pos.Num(); ++i)
		{
			const V3 P = G.Pos[i], N = G.Nor[i];
			G.Pos[i] = V3(-P.Y, P.X, P.Z);
			G.Nor[i] = V3(-N.Y, N.X, N.Z);
		}
		for (int32 i = M.B; i < G.Boxes.Num(); ++i)
		{
			FFrontierGeo::FBoxShape& B = G.Boxes[i];
			B.Center = FVector(-B.Center.Y, B.Center.X, B.Center.Z);
			B.AxisX = FVector(-B.AxisX.Y, B.AxisX.X, B.AxisX.Z);
			B.AxisY = FVector(-B.AxisY.Y, B.AxisY.X, B.AxisY.Z);
		}
	}

	/** Dachschraege: Traufe bei (YLow, ZLow), First bei (YHigh, ZHigh), Breite entlang X. */
	void RoofSlope(FFrontierGeo& G, float X0, float X1, float YLow, float ZLow, float YHigh, float ZHigh, float Overhang, int32 Seed)
	{
		FRandomStream R(Seed);
		const V3 Low(0, YLow, ZLow), High(0, YHigh, ZHigh);
		const V3 Up = (High - Low).GetSafeNormal();
		const V3 X(1, 0, 0);
		V3 N = FVector3f::CrossProduct(X, Up).GetSafeNormal();
		if (N.Z < 0.f) { N = N * -1.f; }
		const float Len = (High - Low).Size() + Overhang;
		const V3 Start = Low - Up * Overhang;
		const float Mid = (X0 + X1) * 0.5f, HalfW = (X1 - X0) * 0.5f;
		// Sparren
		const int32 Rafters = FMath::Max(2, FMath::RoundToInt((X1 - X0) / 100.f));
		for (int32 i = 0; i <= Rafters; ++i)
		{
			const float RX = FMath::Lerp(X0 + 6.f, X1 - 6.f, (float)i / (float)Rafters);
			G.OrientedBox(EM::Wood, Start + Up * (Len * 0.5f) + V3(RX, 0, 0) + N * 1.f, V3(5.f, Len * 0.5f, 7.f), X, Up, Shade(R, 0.55f, 0.7f));
		}
		// Schindelreihen, jede ueberlappt die untere
		const int32 Rows = FMath::Max(3, FMath::RoundToInt(Len / 32.f));
		const float RowLen = Len / (float)Rows;
		const V3 Tilt = (Up * 1.f + N * -0.10f).GetSafeNormal();
		for (int32 r = 0; r < Rows; ++r)
		{
			float SX = X0;
			while (SX < X1 - 1.f)
			{
				const float W = FMath::Min(R.FRandRange(17.f, 31.f), X1 - SX);
				const V3 C = Start + Up * (RowLen * ((float)r + 0.42f) + R.FRandRange(-1.6f, 1.6f)) + V3(SX + W * 0.5f, 0, 0) + N * 12.5f;
				G.OrientedBox(EM::Shingle, C, V3(W * 0.5f - 0.3f, RowLen * 0.62f, 1.5f), X, Tilt, Shade(R, 0.62f, 1.f));
				SX += W;
			}
		}
		FFrontierGeo::FBoxShape B;
		B.Center = FVector(Start + Up * (Len * 0.5f) + V3(Mid, 0, 0) + N * 5.f);
		B.Half = FVector(HalfW, Len * 0.5f, 8.f);
		B.AxisX = FVector(X);
		B.AxisY = FVector(Up);
		G.Boxes.Add(B);
	}

	/** Dreieckige Bohlenwand: Hoehe 0 bei XLow, Hoehe H bei XHigh. */
	void GableBoards(FFrontierGeo& G, float XLow, float XHigh, float Z0, float H, float Y, float Thick, int32 Seed)
	{
		FRandomStream R(Seed);
		const int32 Rows = FMath::Max(2, FMath::RoundToInt(H / 25.f));
		for (int32 r = 0; r < Rows; ++r)
		{
			const float A = H * (float)r / (float)Rows, B = H * (float)(r + 1) / (float)Rows - 0.5f;
			const float XA = FMath::Lerp(XLow, XHigh, A / H), XB = FMath::Lerp(XLow, XHigh, B / H);
			TArray<V2> P = { V2(XA, Z0 + A), V2(XHigh, Z0 + A), V2(XHigh, Z0 + B), V2(XB, Z0 + B) };
			const float Off = R.FRandRange(-1.f, 1.f);
			G.PrismXZ(EM::Wood, P, Y - Thick + Off, Y + Thick + Off, Shade(R, 0.70f, 1.f));
		}
	}

	void DoorLeaf(FFrontierGeo& G, float W, float H, float Z0, int32 Seed)
	{
		FRandomStream R(Seed);
		const int32 Boards = FMath::Max(3, FMath::RoundToInt(W / 19.f));
		for (int32 i = 0; i < Boards; ++i)
		{
			const float A = W * (float)i / (float)Boards, B = W * (float)(i + 1) / (float)Boards - 0.5f;
			G.Box(EM::Wood, V3(A, -2.2f, Z0), V3(B, 2.2f, Z0 + H), Shade(R, 0.62f, 0.88f));
		}
		for (float T = 0.16f; T < 1.f; T += 0.66f) { G.Box(EM::Wood, V3(2, 2, Z0 + H * T - 7), V3(W - 2, 5, Z0 + H * T + 7), Shade(R, 0.5f, 0.6f)); }
		const V3 A(8, 3.6f, Z0 + H * 0.2f), B(W - 8, 3.6f, Z0 + H * 0.78f);
		G.OrientedBox(EM::Wood, (A + B) * 0.5f, V3((B - A).Size() * 0.5f, 1.4f, 6.f), (B - A).GetSafeNormal(), V3(0, 1, 0), Shade(R, 0.5f, 0.6f));
		for (float S = -1.f; S <= 1.f; S += 2.f) { G.Box(EM::Plain, V3(W - 13, S > 0 ? 2.f : -6.f, Z0 + H * 0.47f), V3(W - 10, S > 0 ? 6.f : -2.f, Z0 + H * 0.56f), FLinearColor(0.035f, 0.033f, 0.03f)); }
		G.CollideBox(FVector(0, -4, Z0), FVector(W, 4, Z0 + H));
	}

	void StoneFooting(FFrontierGeo& G, float HX, float HY, int32 Seed)
	{
		// Feldsteinsockel: Kern plus vorstehende Steine an allen Seiten.
		FRandomStream R(Seed);
		G.Box(EM::Rock, V3(-HX + 7, -HY + 7, -120), V3(HX - 7, HY - 7, -14), FLinearColor(0.42f, 0.41f, 0.39f), false);
		for (int32 Side = 0; Side < 4; ++Side)
		{
			const bool bX = Side < 2;
			const float S = Side % 2 == 0 ? 1.f : -1.f;
			const float L = bX ? HX : HY;
			for (int32 Row = 0; Row < 4; ++Row)
			{
				float A = -L + 4.f;
				while (A < L - 8.f)
				{
					const float W = FMath::Min(R.FRandRange(24.f, 46.f), L - 2.f - A);
					const float Z = -28.f - 27.f * (float)Row;
					const V3 C = bX ? V3(A + W * 0.5f, S * (HY - 9.f), Z) : V3(S * (HX - 9.f), A + W * 0.5f, Z);
					const V3 Rad = bX ? V3(W * 0.56f, 11.f, 16.f) : V3(11.f, W * 0.56f, 16.f);
					G.Blob(EM::Rock, C, Rad, 0.28f, R.RandRange(1, 9999), 5, 7, Shade(R, 0.6f, 1.f));
					A += W;
				}
			}
		}
	}

	void FloorBoards(FFrontierGeo& G, float HX, float HY, float Z0, float Z1, int32 Seed)
	{
		FRandomStream R(Seed);
		const int32 Num = FMath::RoundToInt(HY * 2.f / 25.f);
		for (int32 i = 0; i < Num; ++i)
		{
			const float A = -HY + 2.f * HY * (float)i / (float)Num, B = -HY + 2.f * HY * (float)(i + 1) / (float)Num - 0.7f;
			G.Box(EM::Wood, V3(-HX, A, Z0), V3(HX, B, Z1 + R.FRandRange(-0.5f, 0.f)), Shade(R, 0.68f, 1.f));
		}
	}

	void WindowFrame(FFrontierGeo& G, float X, float Z0, float Z1, float HalfW, float Y, FRandomStream& R)
	{
		const FLinearColor T = Shade(R, 0.5f, 0.62f);
		G.Box(EM::Wood, V3(X - HalfW - 6, Y - 9, Z0 - 6), V3(X + HalfW + 6, Y + 9, Z0 + 2), T);
		G.Box(EM::Wood, V3(X - HalfW - 6, Y - 9, Z1 - 2), V3(X + HalfW + 6, Y + 9, Z1 + 6), T);
		G.Box(EM::Wood, V3(X - HalfW - 6, Y - 9, Z0), V3(X - HalfW + 2, Y + 9, Z1), T);
		G.Box(EM::Wood, V3(X + HalfW - 2, Y - 9, Z0), V3(X + HalfW + 6, Y + 9, Z1), T);
		G.Box(EM::Wood, V3(X - 2, Y - 3, Z0), V3(X + 2, Y + 3, Z1), T);
		G.Box(EM::Wood, V3(X - HalfW, Y - 3, (Z0 + Z1) * 0.5f - 2), V3(X + HalfW, Y + 3, (Z0 + Z1) * 0.5f + 2), T);
	}

	// ------------------------------------------------------------ Haende

	void Hand(FFrontierGeo& G, float Mirror, bool bGrip)
	{
		// Rechte Hand: +X zeigt nach vorn, Handflaeche nach -Y (innen), Daumen oben (+Z).
		const V3 Up(0, 0, 1);
		auto P = [&](float X, float Y, float Z) { return V3(X, Y * Mirror, Z); };
		const FLinearColor Skin(1.f, 1.f, 1.f), Dark(0.86f, 0.80f, 0.78f);
		{
			const TArray<V3> Path = { P(-62, 5, -9), P(-40, 2.6f, -5), P(-22, 0.8f, -1.8f), P(-13, 0.2f, -0.6f) };
			const TArray<float> A = { 6.8f, 6.0f, 4.7f, 4.4f }, B = { 7.2f, 6.4f, 5.2f, 5.0f };
			G.Tube(EM::Cloth, Path, A, B, 14, Up, White, 2.f, 3.f, false, EM::Cloth);
			const TArray<V3> Cuff = { P(-16.5f, 0.4f, -1.f), P(-15.5f, 0.35f, -0.9f), P(-12.6f, 0.2f, -0.5f), P(-12.1f, 0.2f, -0.5f) };
			const TArray<float> CA = { 4.6f, 5.1f, 5.0f, 3.2f }, CB = { 5.2f, 5.7f, 5.6f, 3.4f };
			G.Tube(EM::Cloth, Cuff, CA, CB, 14, Up, FLinearColor(0.75f, 0.75f, 0.75f), 2.f, 3.f, false, EM::Cloth);
		}
		{
			const TArray<V3> Path = { P(-16, 0.3f, -0.8f), P(-7, 0, 0), P(-1, 0, 0), P(3, 0.1f, 0), P(6.4f, 0.2f, 0.1f), P(8.4f, 0.1f, 0.2f) };
			const TArray<float> A = { 2.6f, 2.2f, 2.1f, 1.9f, 1.7f, 1.35f }, B = { 3.2f, 2.9f, 3.4f, 4.2f, 4.5f, 4.1f };
			G.Tube(EM::Skin, Path, A, B, 14, Up, Skin, 1.f, 3.f, false, EM::Skin, true);
		}
		const float FingerR[4] = { 1.14f, 1.18f, 1.12f, 0.96f };
		const float FingerL[4] = { 0.95f, 1.03f, 0.97f, 0.80f };
		for (int32 f = 0; f < 4; ++f)
		{
			const float Z = 3.35f - 2.15f * (float)f;
			const float L = FingerL[f], Rf = FingerR[f];
			TArray<V3> Path;
			if (bGrip)
			{
				Path = { P(6.6f, 0.1f, Z), P(8.5f + 2.2f * L, 0.3f, Z), P(11.3f + 0.7f * L, -1.6f, Z), P(11.4f + 0.7f * L, -4.0f, Z - 0.1f), P(9.6f, -5.6f, Z - 0.2f), P(7.4f, -5.3f, Z - 0.2f) };
			}
			else
			{
				const float S = Z * 0.10f;
				Path = { P(6.6f, 0.1f, Z), P(7.f + 4.2f * L, -0.1f, Z + S), P(7.f + 7.3f * L, -1.3f, Z + S * 1.8f), P(7.f + 9.3f * L, -3.1f, Z + S * 2.2f), P(7.f + 10.4f * L, -4.7f, Z + S * 2.3f) };
			}
			TArray<float> R;
			for (int32 i = 0; i < Path.Num(); ++i) { R.Add(Rf * (1.f - 0.055f * (float)i) * (i == 1 ? 1.06f : 1.f)); }
			G.Tube(EM::Skin, Path, R, R, 9, Up, Skin, 0.4f, 3.f, false, EM::Skin, true);
			// Fingernagel
			const V3 Tip = Path.Last(), Prev = Path[Path.Num() - 2];
			const V3 D = (Tip - Prev).GetSafeNormal();
			V3 Back = FVector3f::CrossProduct(D, Up).GetSafeNormal();
			const V3 Palm = P(8.5f, -2.9f, Z);
			if (FVector3f::DotProduct(Back, Tip - Palm) < 0.f) { Back = Back * -1.f; }
			G.Blob(EM::Plain, Tip + Back * (Rf * 0.55f), V3(0.50f, 0.50f, 0.50f) * Rf, 0.f, 1, 6, 8, FLinearColor(0.60f, 0.36f, 0.28f));
		}
		{
			const TArray<V3> Path = bGrip
				? TArray<V3>({ P(0.5f, -0.8f, 2.4f), P(3.6f, -2.6f, 4.2f), P(6.8f, -4.6f, 4.9f), P(9.3f, -5.6f, 4.4f) })
				: TArray<V3>({ P(0.5f, -0.8f, 2.4f), P(3.8f, -2.2f, 5.0f), P(7.0f, -3.2f, 6.6f), P(9.6f, -3.9f, 7.2f) });
			const TArray<float> R = { 1.8f, 1.55f, 1.34f, 1.12f };
			G.Tube(EM::Skin, Path, R, R, 9, V3(0, 1, 0.2f), Skin, 0.4f, 3.f, false, EM::Skin, true);
		}
	}

	void RopeWrap(FFrontierGeo& G, float Z0, float Z1, float Radius)
	{
		TArray<V3> P; TArray<float> R;
		const int32 Turns = FMath::Max(2, FMath::RoundToInt((Z1 - Z0) / 1.1f));
		for (int32 i = 0; i <= Turns * 8; ++i)
		{
			const float A = 6.2832f * (float)i / 8.f;
			P.Add(V3(Radius * FMath::Cos(A), Radius * FMath::Sin(A), Z0 + (Z1 - Z0) * (float)i / (float)(Turns * 8)));
			R.Add(0.6f);
		}
		G.Tube(EM::Rope, P, R, R, 5, V3(0, 0, 1), White, 1.f, 4.f, false, EM::Rope);
	}

	/** Werkzeugstiel entlang Z, Griff bei 0. */
	void Handle(FFrontierGeo& G, float Len, float Bend)
	{
		const TArray<V3> P = { V3(-0.6f, 0, -13), V3(0, 0, -5), V3(0.2f, 0, 6), V3(Bend, 0, Len * 0.55f), V3(0, 0, Len) };
		const TArray<float> R = { 1.75f, 1.45f, 1.4f, 1.5f, 1.65f };
		G.Tube(EM::Wood, P, R, R, 10, V3(1, 0, 0), FLinearColor(0.72f, 0.66f, 0.6f), 0.3f, 1.f, false, EM::Wood, true);
	}

	void StoneHead(FFrontierGeo& G, float Z, float Length, float Height, float Thick, int32 Seed)
	{
		// Keil: hinten dick, vorn eine scharfe, leicht gebogene Schneide.
		const int32 NX = 7, NZ = 6;
		const FLinearColor Tint(0.62f, 0.64f, 0.66f);
		auto Pt = [&](int32 i, int32 k, float S)
		{
			const float U = (float)i / (float)NX, W = (float)k / (float)NZ * 2.f - 1.f;
			const float X = -4.5f + (Length + 4.5f) * U - 2.2f * W * W * U;
			const float HZ = Height * (0.55f + 0.45f * U);
			const float Edge = FMath::Sqrt(FMath::Max(0.f, 1.f - W * W * 0.92f));
			const float Rough = FFrontierTerrain::Noise((float)i * 0.9f + S * 3.f, (float)k * 0.9f, Seed);
			const float Y = Thick * Edge * (1.f - U * 0.97f) * (0.8f + 0.4f * Rough);
			return V3(X, S * Y, Z + HZ * W);
		};
		for (float S = -1.f; S <= 1.f; S += 2.f)
		{
			for (int32 i = 0; i < NX; ++i)
			{
				for (int32 k = 0; k < NZ; ++k)
				{
					const V3 A = Pt(i, k, S), B = Pt(i + 1, k, S), C = Pt(i + 1, k + 1, S), D = Pt(i, k + 1, S);
					V3 N = FVector3f::CrossProduct(C - A, D - B).GetSafeNormal(); // facettiert wie behauener Stein
					if (N.Y * S < 0.f) { N = N * -1.f; }
					const int32 a = G.Vert(A, N, V2(A.X / 30, A.Z / 30), Tint), b = G.Vert(B, N, V2(B.X / 30, B.Z / 30), Tint);
					const int32 c = G.Vert(C, N, V2(C.X / 30, C.Z / 30), Tint), d = G.Vert(D, N, V2(D.X / 30, D.Z / 30), Tint);
					G.Tri(EM::Rock, a, b, c);
					G.Tri(EM::Rock, a, c, d);
				}
			}
		}
		for (int32 k = 0; k < NZ; ++k)
		{
			const V3 A = Pt(0, k, -1), B = Pt(0, k, 1), C = Pt(0, k + 1, 1), D = Pt(0, k + 1, -1), N(-1, 0, 0);
			const int32 a = G.Vert(A, N, V2(A.Y / 30, A.Z / 30), Tint), b = G.Vert(B, N, V2(B.Y / 30, B.Z / 30), Tint), c = G.Vert(C, N, V2(C.Y / 30, C.Z / 30), Tint), d = G.Vert(D, N, V2(D.Y / 30, D.Z / 30), Tint);
			G.Tri(EM::Rock, a, b, c);
			G.Tri(EM::Rock, a, c, d);
		}
	}

	void CampStones(FFrontierGeo& G)
	{
		FRandomStream R(77);
		for (int32 i = 0; i < 11; ++i)
		{
			const float A = 6.2832f * (float)i / 11.f;
			G.Blob(EM::Rock, V3(40 * FMath::Cos(A), 40 * FMath::Sin(A), 5), V3(R.FRandRange(9, 13), R.FRandRange(9, 13), R.FRandRange(8, 12)), 0.4f, 40 + i, 6, 9, Shade(R, 0.5f, 0.9f));
		}
		G.Blob(EM::Plain, V3(0, 0, -1), V3(32, 32, 4), 0.2f, 5, 6, 14, FLinearColor(0.02f, 0.018f, 0.016f));
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = 6.2832f * (float)i / 6.f + 0.3f;
			G.Log(EM::Bark, V3(27 * FMath::Cos(A), 27 * FMath::Sin(A), 3), V3(3 * FMath::Cos(A + 1), 3 * FMath::Sin(A + 1), 36), 3.8f, FLinearColor(0.4f, 0.36f, 0.33f), 8);
		}
	}

	void GrassTuft(FFrontierGeo& G, int32 Seed, float H, int32 Count, EM Mat, float Spread)
	{
		FRandomStream R(Seed);
		for (int32 i = 0; i < Count; ++i)
		{
			const float A = 3.1416f * ((float)i + R.FRandRange(-0.2f, 0.2f)) / (float)Count;
			const V3 Side(FMath::Cos(A), FMath::Sin(A), 0);
			const V3 Dir = V3(-Side.Y * R.FRandRange(-0.25f, 0.25f), Side.X * R.FRandRange(-0.25f, 0.25f), 1).GetSafeNormal();
			const float L = H * R.FRandRange(0.8f, 1.15f);
			G.Card(Mat, V3(R.FRandRange(-Spread, Spread), R.FRandRange(-Spread, Spread), -3), Dir, Side, L, L * 1.5f, 0.f, V3(0, 0, 1), Shade(R, 0.8f, 1.f));
		}
	}
}

float FFrontierModels::TreeHeight(int32 Variant)
{
	static const float H[NumTrees] = { 1500.f, 1850.f, 2150.f, 1250.f, 1450.f, 1250.f, 1500.f };
	return H[FMath::Clamp(Variant, 0, NumTrees - 1)];
}

float FFrontierModels::TrunkRadius(int32 Variant)
{
	static const float R[NumTrees] = { 21.f, 25.f, 29.f, 14.f, 16.f, 27.f, 33.f };
	return R[FMath::Clamp(Variant, 0, NumTrees - 1)];
}

TArray<FName> FFrontierModels::AllIds()
{
	const TCHAR* Names[] = {
		TEXT("Tree0"), TEXT("Tree1"), TEXT("Tree2"), TEXT("Tree3"), TEXT("Tree4"), TEXT("Tree5"), TEXT("Tree6"),
		TEXT("Stump"), TEXT("Boulder0"), TEXT("Boulder1"), TEXT("Boulder2"),
		TEXT("Pickup0"), TEXT("Pickup1"), TEXT("Pickup2"), TEXT("Pickup3"), TEXT("Pickup4"), TEXT("Pickup5"),
		TEXT("Bush"), TEXT("Fern"), TEXT("Flower"), TEXT("Grass"), TEXT("Log"), TEXT("Plank"), TEXT("Bundle"), TEXT("Chip"), TEXT("Flame"),
		TEXT("HandR"), TEXT("HandL"), TEXT("GripR"), TEXT("StoneHatchet"), TEXT("StoneAxe"), TEXT("WoodHammer"),
		TEXT("Foundation"), TEXT("Wall"), TEXT("DoorWall"), TEXT("DoorWall.Leaf"), TEXT("WindowWall"), TEXT("Floor"), TEXT("Roof"), TEXT("Gable"),
		TEXT("Stairs"), TEXT("Fence"), TEXT("Gate"), TEXT("Gate.Leaf"), TEXT("Camp"), TEXT("Workbench"), TEXT("Cabin"), TEXT("Cabin.Leaf"), TEXT("Storehouse") };
	TArray<FName> Out;
	for (const TCHAR* N : Names) { Out.Add(FName(N)); }
	return Out;
}

bool FFrontierModels::Make(FName Id, FFrontierGeo& G)
{
	const FString S = Id.ToString();
	FRandomStream R(11);

	for (int32 i = 0; i < NumTrees; ++i)
	{
		if (S == FString::Printf(TEXT("Tree%d"), i)) { if (IsConifer(i)) { Conifer(G, i); } else { Deciduous(G, i); } return true; }
	}
	for (int32 i = 0; i < 3; ++i)
	{
		if (S == FString::Printf(TEXT("Boulder%d"), i))
		{
			const V3 Rad(105.f + 18.f * (float)i, 85.f + 10.f * (float)i, 72.f + 16.f * (float)i);
			G.Blob(EM::Rock, V3(0, 0, 22), Rad, 0.62f, 60 + i * 5, 18, 26, FLinearColor(0.85f, 0.85f, 0.82f));
			G.CollideBox(FVector(-Rad.X * 0.75, -Rad.Y * 0.75, -20), FVector(Rad.X * 0.75, Rad.Y * 0.75, 20 + Rad.Z * 0.8));
			return true;
		}
	}
	if (S == TEXT("Stump"))
	{
		const TArray<V3> P = { V3(0, 0, -30), V3(0, 0, 0), V3(0, 0, 14), V3(1, 0, 34) };
		const TArray<float> Q = { 38, 33, 27, 25 };
		G.Tube(EM::Bark, P, Q, Q, 14, V3(1, 0, 0), White, 2.f, 0.5f, true, EM::Endgrain);
		for (int32 i = 0; i < 5; ++i)
		{
			const float A = 1.2566f * (float)i;
			const V3 D(FMath::Cos(A), FMath::Sin(A), 0);
			const TArray<V3> RP = { D * 18.f + V3(0, 0, 12), D * 40.f + V3(0, 0, 1), D * 62.f + V3(0, 0, -10) };
			const TArray<float> RR = { 9, 6.5f, 3 };
			G.Tube(EM::Bark, RP, RR, RR, 7, V3(0, 0, 1), White, 1.f, 0.5f, false, EM::Bark);
		}
		G.CollideBox(FVector(-20, -20, -20), FVector(20, 20, 32));
		return true;
	}
	if (S == TEXT("Pickup0")) // Ast
	{
		const TArray<V3> P = { V3(-42, 0, 3), V3(-14, 4, 5), V3(12, -2, 4), V3(44, 5, 3) };
		const TArray<float> Q = { 2.8f, 2.5f, 2.1f, 1.2f };
		G.Tube(EM::Bark, P, Q, Q, 7, V3(0, 0, 1), White, 1.f, 1.f, true, EM::Endgrain);
		const TArray<V3> P2 = { V3(4, 0, 4), V3(24, 17, 7) };
		const TArray<float> Q2 = { 1.6f, 0.7f };
		G.Tube(EM::Bark, P2, Q2, Q2, 5, V3(0, 0, 1), White, 1.f, 1.f, false, EM::Bark);
		const TArray<V3> P3 = { V3(-20, 3, 4), V3(-2, -15, 6) };
		G.Tube(EM::Bark, P3, Q2, Q2, 5, V3(0, 0, 1), White, 1.f, 1.f, false, EM::Bark);
		return true;
	}
	if (S == TEXT("Pickup1")) // Steine
	{
		G.Blob(EM::Rock, V3(0, 0, 4), V3(12, 9, 7), 0.4f, 3, 8, 11, White);
		G.Blob(EM::Rock, V3(14, 9, 2), V3(6, 5, 4), 0.4f, 8, 6, 8, FLinearColor(0.75f, 0.75f, 0.75f));
		return true;
	}
	if (S == TEXT("Pickup2")) { GrassTuft(G, 5, 72.f, 6, EM::Grass, 5.f); for (FLinearColor& C : G.Col) { C.R *= 1.35f; C.B *= 0.6f; } return true; } // Faserpflanze
	if (S == TEXT("Bush") || S == TEXT("Pickup3"))
	{
		const bool bBerries = S == TEXT("Pickup3");
		for (int32 i = 0; i < 30; ++i)
		{
			const float A = R.FRandRange(0.f, 6.28f), E = R.FRandRange(0.05f, 1.3f);
			const V3 D(FMath::Cos(A) * FMath::Cos(E), FMath::Sin(A) * FMath::Cos(E), FMath::Sin(E));
			const V3 Side = FVector3f::CrossProduct(D, V3(0.2f, 0.1f, 1)).GetSafeNormal();
			G.Card(EM::Leaves, D * 8.f + V3(0, 0, 8), D, Side, R.FRandRange(50.f, 78.f), 60.f, 10.f, (D + V3(0, 0, 0.6f)).GetSafeNormal(), Shade(R, 0.6f, 0.9f));
		}
		if (bBerries)
		{
			for (int32 i = 0; i < 26; ++i)
			{
				const float A = R.FRandRange(0.f, 6.28f), E = R.FRandRange(0.1f, 1.2f), L = R.FRandRange(46.f, 60.f);
				G.Blob(EM::Plain, V3(FMath::Cos(A) * FMath::Cos(E), FMath::Sin(A) * FMath::Cos(E), FMath::Sin(E)) * L + V3(0, 0, 8), V3(2.8f, 2.8f, 2.8f), 0.05f, i, 4, 6, FLinearColor(0.42f, 0.012f, 0.03f));
			}
		}
		return true;
	}
	if (S == TEXT("Pickup4")) // Pilze
	{
		for (int32 i = 0; i < 3; ++i)
		{
			const V3 B(i == 0 ? 0.f : (i == 1 ? 11.f : -8.f), i == 0 ? 0.f : (i == 1 ? 5.f : 9.f), 0);
			const float K = i == 0 ? 1.f : 0.65f;
			G.Log(EM::Plain, B + V3(0, 0, -3), B + V3(0.5f, 0, 10 * K), 2.4f * K, FLinearColor(0.72f, 0.64f, 0.5f), 9);
			G.Blob(EM::Plain, B + V3(0.5f, 0, 10 * K), V3(7.5f, 7.5f, 4.f) * K, 0.12f, i + 2, 8, 14, FLinearColor(0.24f, 0.095f, 0.035f));
		}
		return true;
	}
	if (S == TEXT("Pickup5")) // Tannenzapfen
	{
		for (int32 Row = 0; Row < 8; ++Row)
		{
			const float T = (float)Row / 7.f, Rad = 5.2f * FMath::Sin(0.5f + T * 2.3f);
			for (int32 i = 0; i < 8; ++i)
			{
				const float A = 0.785f * (float)i + 0.39f * (float)(Row % 2);
				G.Blob(EM::Plain, V3(-8 + 16 * T, FMath::Cos(A) * Rad, 5 + FMath::Sin(A) * Rad), V3(2.6f, 1.6f, 1.6f), 0.2f, i, 3, 4, FLinearColor(0.17f, 0.085f, 0.04f));
			}
		}
		return true;
	}
	if (S == TEXT("Fern"))
	{
		for (int32 i = 0; i < 11; ++i)
		{
			const float A = 0.571f * (float)i + R.FRandRange(-0.15f, 0.15f);
			const V3 O(FMath::Cos(A), FMath::Sin(A), 0);
			const float L = R.FRandRange(65.f, 95.f);
			G.Card(EM::Fern, V3(0, 0, -2), (O + V3(0, 0, R.FRandRange(0.8f, 1.3f))).GetSafeNormal(), V3(-O.Y, O.X, 0), L, L * 0.45f, L * 0.55f, (V3(0, 0, 1) + O * 0.2f).GetSafeNormal(), Shade(R, 0.7f, 1.f), 4);
		}
		return true;
	}
	if (S == TEXT("Flower"))
	{
		GrassTuft(G, 21, 30.f, 3, EM::Grass, 6.f);
		for (int32 i = 0; i < 5; ++i)
		{
			const V3 B(R.FRandRange(-13.f, 13.f), R.FRandRange(-13.f, 13.f), 0);
			const float H = R.FRandRange(24.f, 36.f);
			G.Log(EM::Plain, B, B + V3(1, 0, H), 0.45f, FLinearColor(0.08f, 0.16f, 0.03f), 4);
			for (int32 k = 0; k < 6; ++k)
			{
				const float A = 1.047f * (float)k;
				G.Blob(EM::Plain, B + V3(1 + 2.6f * FMath::Cos(A), 2.6f * FMath::Sin(A), H), V3(1.7f, 1.7f, 0.5f), 0.f, k, 2, 5, FLinearColor(0.82f, 0.80f, 0.86f));
			}
			G.Blob(EM::Plain, B + V3(1, 0, H + 0.4f), V3(1.5f, 1.5f, 0.9f), 0.f, 1, 3, 5, FLinearColor(0.85f, 0.48f, 0.03f));
		}
		return true;
	}
	if (S == TEXT("Grass")) { GrassTuft(G, 9, 34.f, 4, EM::Grass, 16.f); return true; }
	if (S == TEXT("Log")) { G.Log(EM::Bark, V3(-55, 0, 14), V3(55, 0, 14), 15.f, White, 14); return true; }
	if (S == TEXT("Plank"))
	{
		for (int32 i = 0; i < 4; ++i)
		{
			const float Y = i % 2 ? 12.f : -12.f, Z = i < 2 ? 0.f : 6.f;
			G.Box(EM::Wood, V3(-55 + R.FRandRange(-4.f, 4.f), Y - 11, Z), V3(55 + R.FRandRange(-4.f, 4.f), Y + 11, Z + 5), Shade(R, 0.8f, 1.f));
		}
		return true;
	}
	if (S == TEXT("Bundle"))
	{
		G.Blob(EM::Cloth, V3(0, 0, 11), V3(17, 15, 13), 0.25f, 4, 10, 14, FLinearColor(1.2f, 1.0f, 0.75f));
		G.Blob(EM::Cloth, V3(0, 0, 26), V3(6, 6, 5), 0.4f, 9, 6, 9, FLinearColor(1.2f, 1.0f, 0.75f));
		const TArray<V3> P = { V3(0, 0, 21.5f), V3(0, 0, 23.5f) };
		const TArray<float> Q = { 5.4f, 5.4f };
		G.Tube(EM::Rope, P, Q, Q, 10, V3(1, 0, 0), White, 2.f, 4.f, false, EM::Rope);
		return true;
	}
	if (S == TEXT("Chip")) { G.Box(EM::Plain, V3(-3.2f, -1.3f, -0.4f), V3(3.2f, 1.3f, 0.4f), White); return true; }
	if (S == TEXT("Flame"))
	{
		const TArray<V3> P = { V3(0, 0, 0), V3(1, 0, 14), V3(-1.5f, 1, 34), V3(1.5f, -1, 56), V3(0, 0, 74) };
		const TArray<float> Q = { 9, 14, 10.5f, 5, 0.4f };
		G.Tube(EM::Flame, P, Q, Q, 9, V3(1, 0, 0), White, 1.f, 1.f, false, EM::Flame);
		return true;
	}

	// ---- Haende und Werkzeuge
	if (S == TEXT("HandR")) { Hand(G, 1.f, false); return true; }
	if (S == TEXT("HandL")) { Hand(G, -1.f, false); return true; }
	if (S == TEXT("GripR")) { Hand(G, 1.f, true); return true; }
	if (S == TEXT("StoneHatchet")) { Handle(G, 30.f, 0.6f); StoneHead(G, 25.f, 10.5f, 5.f, 2.6f, 4); RopeWrap(G, 20.5f, 29.5f, 2.3f); return true; }
	if (S == TEXT("StoneAxe")) { Handle(G, 44.f, 1.2f); StoneHead(G, 37.f, 15.f, 8.f, 3.4f, 9); RopeWrap(G, 31.f, 43.f, 2.5f); return true; }
	if (S == TEXT("WoodHammer"))
	{
		Handle(G, 34.f, 0.3f);
		const TArray<V3> P = { V3(-9.5f, 0, 31), V3(-8.5f, 0, 31), V3(8.5f, 0, 31), V3(9.5f, 0, 31) };
		const TArray<float> Q = { 4.8f, 5.6f, 5.6f, 4.8f };
		G.Tube(EM::Bark, P, Q, Q, 14, V3(0, 0, 1), FLinearColor(0.9f, 0.85f, 0.8f), 1.f, 1.f, true, EM::Endgrain);
		RopeWrap(G, 23.f, 26.f, 1.9f);
		return true;
	}

	// ---- Bauteile
	if (S == TEXT("Foundation"))
	{
		StoneFooting(G, 150, 150, 31);
		FloorBoards(G, 150, 150, -14, 0, 32);
		G.CollideBox(FVector(-150, -150, -120), FVector(150, 150, 0));
		return true;
	}
	if (S == TEXT("Floor"))
	{
		FloorBoards(G, 150, 150, -7, 0, 41);
		for (float X = -100.f; X <= 100.f; X += 100.f) { G.Box(EM::Wood, V3(X - 6, -150, -20), V3(X + 6, 150, -7), Shade(R, 0.55f, 0.65f)); }
		G.CollideBox(FVector(-150, -150, -20), FVector(150, 150, 0));
		return true;
	}
	if (S == TEXT("Wall") || S == TEXT("DoorWall") || S == TEXT("WindowWall"))
	{
		const bool bDoor = S == TEXT("DoorWall"), bWindow = S == TEXT("WindowWall");
		const float O = (bDoor || bWindow) ? 50.f : 0.f;
		PlankWall(G, -150, 150, 0, 300, 0, 6, -O, O, bWindow ? 100.f : 0.f, bWindow ? 200.f : 215.f, bDoor ? 52 : (bWindow ? 53 : 51));
		for (float X = -141.f; X <= 141.f; X += (O > 0.f ? 282.f : 141.f)) { Post(G, X, 0, 0, 300, 9, R); }
		if (bDoor)
		{
			Post(G, -56, 0, 0, 215, 8, R);
			Post(G, 56, 0, 0, 215, 8, R);
			G.Box(EM::Wood, V3(-64, -9, 213), V3(64, 9, 228), Shade(R, 0.55f, 0.65f));
		}
		if (bWindow) { WindowFrame(G, 0, 100, 200, 50, 0, R); }
		return true;
	}
	if (S == TEXT("DoorWall.Leaf")) { DoorLeaf(G, 99, 212, 1, 61); return true; }
	if (S == TEXT("Cabin.Leaf")) { DoorLeaf(G, 99, 207, 1, 62); return true; }
	if (S == TEXT("Gate.Leaf")) { DoorLeaf(G, 249, 125, 12, 63); return true; }
	if (S == TEXT("Roof")) { RoofSlope(G, -150, 150, -150, 0, 150, 150, 32, 71); return true; }
	if (S == TEXT("Gable"))
	{
		GableBoards(G, -150, 150, 0, 150, 0, 6, 73);
		// Kollision als schmale Stufen unter der Schraege
		for (int32 i = 0; i < 5; ++i) { G.CollideBox(FVector(-150 + 60 * i, -8, 0), FVector(-90 + 60 * i, 8, 15 + 30 * i)); }
		return true;
	}
	if (S == TEXT("Stairs"))
	{
		for (int32 i = 0; i < 12; ++i)
		{
			const float Y = -150.f + 25.f * (float)i, Z = 25.f * (float)(i + 1);
			G.Box(EM::Wood, V3(-68, Y - 2, Z - 5), V3(68, Y + 25, Z), Shade(R, 0.7f, 1.f));
			G.CollideBox(FVector(-75, Y, FMath::Max(0.f, Z - 60.f)), FVector(75, Y + 25, Z));
		}
		const V3 A(0, -150, 0), B(0, 150, 300);
		const V3 Up = (B - A).GetSafeNormal();
		for (float X = -70.f; X <= 70.f; X += 140.f) { G.OrientedBox(EM::Wood, (A + B) * 0.5f + V3(X, 0, -2), V3(4, (B - A).Size() * 0.5f - 6.f, 14), V3(1, 0, 0), Up, Shade(R, 0.55f, 0.65f)); }
		return true;
	}
	if (S == TEXT("Fence"))
	{
		for (float X = -146.f; X <= 146.f; X += 97.3f) { G.Log(EM::Bark, V3(X, 0, -45), V3(X + R.FRandRange(-1.5f, 1.5f), 0, R.FRandRange(108.f, 118.f)), 7.5f, Shade(R, 0.7f, 1.f), 9); }
		for (float Z = 40.f; Z <= 90.f; Z += 47.f) { G.Log(EM::Bark, V3(-155, 5, Z + R.FRandRange(-3.f, 3.f)), V3(155, 5, Z + R.FRandRange(-3.f, 3.f)), 5.5f, Shade(R, 0.75f, 1.f), 9); }
		G.CollideBox(FVector(-150, -8, -30), FVector(150, 10, 115));
		return true;
	}
	if (S == TEXT("Gate"))
	{
		for (float X = -138.f; X <= 138.f; X += 276.f)
		{
			G.Log(EM::Bark, V3(X, 0, -45), V3(X, 0, 250), 12.f, White, 12);
			G.CollideBox(FVector(X - 10, -10, -30), FVector(X + 10, 10, 250));
		}
		G.Log(EM::Bark, V3(-165, 0, 238), V3(165, 0, 238), 9.f, Shade(R, 0.8f, 1.f), 10);
		G.CollideBox(FVector(-160, -8, 229), FVector(160, 8, 247));
		return true;
	}
	if (S == TEXT("Camp"))
	{
		CampStones(G);
		G.Log(EM::Bark, V3(-58, 66, 11), V3(58, 70, 11), 12.f, White, 12);
		G.CollideBox(FVector(-58, 56, 0), FVector(58, 80, 22));
		return true;
	}
	if (S == TEXT("Workbench"))
	{
		for (int32 i = 0; i < 4; ++i) { G.Box(EM::Wood, V3(-90, -40.f + 20.f * (float)i, 82), V3(90, -20.7f + 20.f * (float)i, 90 + R.FRandRange(-0.4f, 0.4f)), Shade(R, 0.75f, 1.f)); }
		for (float X = -78.f; X <= 78.f; X += 156.f) { for (float Y = -30.f; Y <= 30.f; Y += 60.f) { Post(G, X, Y, 0, 82, 5.5f, R); } }
		G.Box(EM::Wood, V3(-78, -32, 22), V3(78, 32, 27), Shade(R, 0.6f, 0.75f));
		G.Box(EM::Wood, V3(-84, 27, 66), V3(84, 33, 80), Shade(R, 0.55f, 0.65f));
		G.Box(EM::Wood, V3(-88, 34, 90), V3(88, 38, 118), Shade(R, 0.65f, 0.8f));
		G.Log(EM::Bark, V3(-50, -12, 37), V3(-6, -9, 37), 9.f, White, 10);
		G.Log(EM::Bark, V3(-44, 10, 36), V3(2, 12, 36), 8.f, White, 10);
		G.Box(EM::Wood, V3(18, -22, 27), V3(66, 18, 52), Shade(R, 0.8f, 1.f));
		G.Box(EM::Wood, V3(-62, -20, 90), V3(20, -6, 93), Shade(R, 0.9f, 1.f));
		G.Blob(EM::Rock, V3(52, 5, 94), V3(9, 7, 5), 0.4f, 3, 7, 10, White);
		G.CollideBox(FVector(-90, -40, 0), FVector(90, 40, 92));
		return true;
	}
	if (S == TEXT("Cabin"))
	{
		StoneFooting(G, 250, 200, 81);
		FloorBoards(G, 250, 200, -14, 0, 82);
		G.CollideBox(FVector(-250, -200, -120), FVector(250, 200, 0));
		// Vorn (Tuer) und hinten
		PlankWall(G, -245, 245, 0, 250, -194, 6, -50, 50, 0, 210, 83);
		PlankWall(G, -245, 245, 0, 250, 194, 6, -50, 50, 100, 190, 84);
		WindowFrame(G, 0, 100, 190, 50, 194, R);
		// Seiten: in X gebaut und um 90 Grad gedreht
		const FMark M = Mark(G);
		PlankWall(G, -194, 194, 0, 250, -244, 6, -45, 45, 100, 190, 85);
		PlankWall(G, -194, 194, 0, 250, 244, 6, 0, 0, 0, 0, 86);
		WindowFrame(G, 0, 100, 190, 45, -244, R);
		GableBoards(G, -194, 0, 250, 116, -244, 6, 87);
		GableBoards(G, 194, 0, 250, 116, -244, 6, 88);
		GableBoards(G, -194, 0, 250, 116, 244, 6, 89);
		GableBoards(G, 194, 0, 250, 116, 244, 6, 90);
		Turn90(G, M);
		for (float X = -243.f; X <= 243.f; X += 486.f) { for (float Y = -193.f; Y <= 193.f; Y += 386.f) { Post(G, X, Y, 0, 250, 11, R); } }
		Post(G, -56, -194, 0, 210, 8, R);
		Post(G, 56, -194, 0, 210, 8, R);
		G.Box(EM::Wood, V3(-64, -203, 208), V3(64, -185, 222), Shade(R, 0.55f, 0.65f));
		RoofSlope(G, -280, 280, -200, 250, 0, 370, 42, 91);
		RoofSlope(G, -280, 280, 200, 250, 0, 370, 42, 92);
		G.Log(EM::Bark, V3(-284, 0, 384), V3(284, 0, 384), 8.f, White, 9);
		// Schornstein und Stufen
		for (int32 i = 0; i < 9; ++i) { G.Blob(EM::Rock, V3(150, 95, 300.f + 17.f * (float)i), V3(31, 31, 13), 0.22f, 200 + i, 6, 10, Shade(R, 0.6f, 0.95f)); }
		for (int32 i = 0; i < 4; ++i)
		{
			const float D = 34.f * (float)(i + 1), Z = -28.f * (float)(i + 1);
			G.Box(EM::Rock, V3(-68, -200 - D, Z - 60), V3(68, -200 - D + 34, Z), Shade(R, 0.6f, 0.9f), true);
		}
		return true;
	}
	if (S == TEXT("Storehouse"))
	{
		StoneFooting(G, 180, 140, 101);
		FloorBoards(G, 180, 140, -14, 0, 102);
		G.CollideBox(FVector(-180, -140, -120), FVector(180, 140, 0));
		PlankWall(G, -175, 175, 0, 210, -134, 6, 0, 0, 0, 0, 103);
		PlankWall(G, -175, 175, 0, 210, 134, 6, 0, 0, 0, 0, 104);
		const FMark M = Mark(G);
		PlankWall(G, -134, 134, 0, 210, -174, 6, 0, 0, 0, 0, 105);
		PlankWall(G, -134, 134, 0, 210, 174, 6, 0, 0, 0, 0, 106);
		GableBoards(G, -134, 0, 210, 84, -174, 6, 107);
		GableBoards(G, 134, 0, 210, 84, -174, 6, 108);
		GableBoards(G, -134, 0, 210, 84, 174, 6, 109);
		GableBoards(G, 134, 0, 210, 84, 174, 6, 110);
		Turn90(G, M);
		for (float X = -173.f; X <= 173.f; X += 346.f) { for (float Y = -133.f; Y <= 133.f; Y += 266.f) { Post(G, X, Y, 0, 210, 11, R); } }
		// Grosses zweifluegeliges Tor (fest), Griffe, Querbalken
		for (int32 L = -1; L <= 1; L += 2)
		{
			for (int32 i = 0; i < 4; ++i)
			{
				const float A = (float)L * (2.f + 19.f * (float)i), B = (float)L * (20.f + 19.f * (float)i);
				G.Box(EM::Wood, V3(FMath::Min(A, B), -146, 4), V3(FMath::Max(A, B), -141, 178), Shade(R, 0.5f, 0.7f));
			}
			const float A = (float)L * 3.f, B = (float)L * 77.f;
			G.Box(EM::Wood, V3(FMath::Min(A, B), -150, 32), V3(FMath::Max(A, B), -146, 46), Shade(R, 0.42f, 0.5f));
			G.Box(EM::Wood, V3(FMath::Min(A, B), -150, 138), V3(FMath::Max(A, B), -146, 152), Shade(R, 0.42f, 0.5f));
			G.Box(EM::Plain, V3((float)L * 10.f - 1.5f, -153, 84), V3((float)L * 10.f + 1.5f, -146, 104), FLinearColor(0.035f, 0.033f, 0.03f));
		}
		G.Box(EM::Wood, V3(-88, -150, 179), V3(88, -139, 192), Shade(R, 0.5f, 0.6f));
		RoofSlope(G, -205, 205, -140, 210, 0, 294, 38, 111);
		RoofSlope(G, -205, 205, 140, 210, 0, 294, 38, 112);
		G.Log(EM::Bark, V3(-209, 0, 308), V3(209, 0, 308), 7.f, White, 9);
		return true;
	}
	return false;
}
