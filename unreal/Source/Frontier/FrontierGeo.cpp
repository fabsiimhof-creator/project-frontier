#include "FrontierGeo.h"
#include "FrontierTerrain.h"

int32 FFrontierGeo::Vert(const FVector3f& P, const FVector3f& N, const FVector2f& T, const FLinearColor& C)
{
	Pos.Add(P);
	Nor.Add(N);
	UV.Add(T);
	Col.Add(C);
	return Pos.Num() - 1;
}

void FFrontierGeo::Tri(EFrontierMat Mat, int32 A, int32 B, int32 C)
{
	const FVector3f Face = FVector3f::CrossProduct(Pos[C] - Pos[A], Pos[B] - Pos[A]);
	if (Face.SizeSquared() < 1.e-8f) { return; }
	const FVector3f Want = Nor[A] + Nor[B] + Nor[C];
	TArray<int32>& T = Tris[(int32)Mat];
	T.Add(A);
	if (FVector3f::DotProduct(Face, Want) >= 0.f) { T.Add(B); T.Add(C); }
	else { T.Add(C); T.Add(B); }
}

void FFrontierGeo::OrientedBox(EFrontierMat Mat, const FVector3f& Center, const FVector3f& Half, const FVector3f& AxisX, const FVector3f& AxisY, const FLinearColor& Tint, bool bCollide)
{
	const FVector3f Axes[3] = { AxisX, AxisY, FVector3f::CrossProduct(AxisX, AxisY).GetSafeNormal() };
	const float H[3] = { Half.X, Half.Y, Half.Z };
	const float Offset = FFrontierTerrain::Noise(Center.X * 0.37f + 5.f, Center.Z * 0.41f + Center.Y * 0.23f, 3) * 7.f;
	for (int32 F = 0; F < 3; ++F)
	{
		int32 U = (F + 1) % 3, V = (F + 2) % 3;
		if (H[V] > H[U]) { const int32 Tmp = U; U = V; V = Tmp; }
		for (float S = -1.f; S <= 1.f; S += 2.f)
		{
			const FVector3f N = Axes[F] * S;
			int32 Id[4];
			for (int32 k = 0; k < 4; ++k)
			{
				const float SU = (k == 1 || k == 2) ? 1.f : -1.f;
				const float SV = k >= 2 ? 1.f : -1.f;
				const FVector3f P = Center + N * H[F] + Axes[U] * (H[U] * SU) + Axes[V] * (H[V] * SV);
				Id[k] = Vert(P, N, FVector2f(H[U] * SU / 100.f + Offset, H[V] * SV / 100.f + Offset * 0.61f), Tint);
			}
			Tri(Mat, Id[0], Id[1], Id[2]);
			Tri(Mat, Id[0], Id[2], Id[3]);
		}
	}
	if (bCollide)
	{
		FBoxShape B;
		B.Center = FVector(Center);
		B.Half = FVector(Half);
		B.AxisX = FVector(AxisX);
		B.AxisY = FVector(AxisY);
		Boxes.Add(B);
	}
}

void FFrontierGeo::Box(EFrontierMat Mat, const FVector3f& Min, const FVector3f& Max, const FLinearColor& Tint, bool bCollide)
{
	OrientedBox(Mat, (Min + Max) * 0.5f, (Max - Min) * 0.5f, FVector3f(1, 0, 0), FVector3f(0, 1, 0), Tint, bCollide);
}

void FFrontierGeo::PrismXZ(EFrontierMat Mat, const TArray<FVector2f>& Points, float Y0, float Y1, const FLinearColor& Tint)
{
	const int32 Num = Points.Num();
	FVector2f Mid(0.f, 0.f);
	for (const FVector2f& P : Points) { Mid = Mid + P * (1.f / (float)Num); }
	for (int32 S = 0; S < 2; ++S)
	{
		const FVector3f N(0.f, S == 0 ? -1.f : 1.f, 0.f);
		const float Y = S == 0 ? Y0 : Y1;
		const int32 First = Pos.Num();
		for (const FVector2f& P : Points) { Vert(FVector3f(P.X, Y, P.Y), N, FVector2f(P.X / 100.f, P.Y / 100.f), Tint); }
		for (int32 i = 1; i + 1 < Num; ++i) { Tri(Mat, First, First + i, First + i + 1); }
	}
	for (int32 i = 0; i < Num; ++i)
	{
		const FVector2f A = Points[i], B = Points[(i + 1) % Num];
		FVector3f N = FVector3f(B.Y - A.Y, 0.f, A.X - B.X).GetSafeNormal();
		const FVector2f Out = (A + B) * 0.5f - Mid;
		if (N.X * Out.X + N.Z * Out.Y < 0.f) { N = N * -1.f; }
		const float L = FMath::Sqrt((B.X - A.X) * (B.X - A.X) + (B.Y - A.Y) * (B.Y - A.Y)) / 100.f;
		const float W = (Y1 - Y0) / 100.f;
		const int32 V0 = Vert(FVector3f(A.X, Y0, A.Y), N, FVector2f(0, 0), Tint);
		const int32 V1 = Vert(FVector3f(B.X, Y0, B.Y), N, FVector2f(L, 0), Tint);
		const int32 V2 = Vert(FVector3f(B.X, Y1, B.Y), N, FVector2f(L, W), Tint);
		const int32 V3 = Vert(FVector3f(A.X, Y1, A.Y), N, FVector2f(0, W), Tint);
		Tri(Mat, V0, V1, V2);
		Tri(Mat, V0, V2, V3);
	}
}

void FFrontierGeo::Tube(EFrontierMat Mat, const TArray<FVector3f>& Path, const TArray<float>& RadiusA, const TArray<float>& RadiusB, int32 Sides,
	const FVector3f& Up, const FLinearColor& Tint, float UTile, float VTile, bool bCaps, EFrontierMat CapMat, bool bRoundCaps)
{
	TArray<FVector3f> P = Path;
	TArray<float> RA = RadiusA, RB = RadiusB;
	if (bRoundCaps)
	{
		// Halbkugel-Enden: zusaetzliche Ringe mit abnehmendem Radius.
		const FVector3f D0 = (P[0] - P[1]).GetSafeNormal();
		const FVector3f D1 = (P.Last() - P[P.Num() - 2]).GetSafeNormal();
		const float A0 = RA[0], B0 = RB[0], A1 = RA.Last(), B1 = RB.Last();
		const FVector3f S = P[0], E = P.Last();
		for (int32 i = 1; i <= 3; ++i)
		{
			const float Ang = (float)i / 3.f * 1.5f;
			const float C = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
			P.Insert(S + D0 * (Sn * FMath::Min(A0, B0)), 0);
			RA.Insert(A0 * C, 0);
			RB.Insert(B0 * C, 0);
			P.Add(E + D1 * (Sn * FMath::Min(A1, B1)));
			RA.Add(A1 * C);
			RB.Add(B1 * C);
		}
	}
	const int32 Num = P.Num();
	const int32 First = Pos.Num();
	float Along = 0.f;
	for (int32 i = 0; i < Num; ++i)
	{
		const FVector3f Dir = (P[FMath::Min(i + 1, Num - 1)] - P[FMath::Max(i - 1, 0)]).GetSafeNormal();
		const FVector3f A = FVector3f::CrossProduct(Up, Dir).GetSafeNormal();
		const FVector3f B = FVector3f::CrossProduct(Dir, A).GetSafeNormal();
		if (i > 0) { Along += (P[i] - P[i - 1]).Size(); }
		// Neigung der Oberflaeche, damit sich Verjuengungen weich schattieren.
		const int32 I0 = FMath::Max(i - 1, 0), I1 = FMath::Min(i + 1, Num - 1);
		const float Len = FMath::Max(0.01f, (P[I1] - P[I0]).Size());
		const float Taper = (RA[I0] - RA[I1]) / Len;
		for (int32 s = 0; s <= Sides; ++s)
		{
			const float Ang = 2.f * PI * (float)s / (float)Sides;
			const float C = FMath::Cos(Ang), Sn = FMath::Sin(Ang);
			const FVector3f N = (A * (C / FMath::Max(RA[i], 0.01f)) + B * (Sn / FMath::Max(RB[i], 0.01f))).GetSafeNormal();
			Vert(P[i] + A * (C * RA[i]) + B * (Sn * RB[i]), (N + Dir * Taper).GetSafeNormal(),
				// Bei Holz laeuft die Maserung in U, also Koordinaten tauschen.
				Mat == EFrontierMat::Wood ? FVector2f(Along / 100.f * VTile, (float)s / (float)Sides * UTile) : FVector2f((float)s / (float)Sides * UTile, Along / 100.f * VTile), Tint);
		}
	}
	const int32 Row = Sides + 1;
	for (int32 i = 0; i + 1 < Num; ++i)
	{
		for (int32 s = 0; s < Sides; ++s)
		{
			const int32 V = First + i * Row + s;
			Tri(Mat, V, V + 1, V + Row + 1);
			Tri(Mat, V, V + Row + 1, V + Row);
		}
	}
	if (!bCaps) { return; }
	for (int32 E = 0; E < 2; ++E)
	{
		const int32 i = E == 0 ? 0 : Num - 1;
		const FVector3f N = E == 0 ? (P[0] - P[1]).GetSafeNormal() : (P[Num - 1] - P[Num - 2]).GetSafeNormal();
		const int32 Mid = Vert(P[i], N, FVector2f(0.5f, 0.5f), Tint);
		for (int32 s = 0; s <= Sides; ++s)
		{
			const float Ang = 2.f * PI * (float)s / (float)Sides;
			const FVector3f Rim = Pos[First + i * Row + s];
			Vert(Rim, N, FVector2f(0.5f + 0.5f * FMath::Cos(Ang), 0.5f + 0.5f * FMath::Sin(Ang)), Tint);
		}
		for (int32 s = 0; s < Sides; ++s) { Tri(CapMat, Mid, Mid + 1 + s, Mid + 2 + s); }
	}
}

void FFrontierGeo::Log(EFrontierMat Mat, const FVector3f& A, const FVector3f& B, float Radius, const FLinearColor& Tint, int32 Sides)
{
	const FVector3f Dir = (B - A).GetSafeNormal();
	const FVector3f Up = FMath::Abs(Dir.Z) > 0.9f ? FVector3f(1, 0, 0) : FVector3f(0, 0, 1);
	const TArray<FVector3f> Path = { A, B };
	const TArray<float> R = { Radius, Radius * 0.93f };
	const EFrontierMat Cap = (Mat == EFrontierMat::Bark || Mat == EFrontierMat::Birch) ? EFrontierMat::Endgrain : Mat;
	Tube(Mat, Path, R, R, Sides, Up, Tint, FMath::Max(1.f, FMath::RoundToFloat(Radius / 14.f)), 0.6f, true, Cap);
}

void FFrontierGeo::Blob(EFrontierMat Mat, const FVector3f& Center, const FVector3f& Radius, float Rough, int32 Seed, int32 Rings, int32 Sides, const FLinearColor& Tint)
{
	auto Point = [&](float U, float V)
	{
		const float Phi = V * PI, Theta = U * 2.f * PI;
		const FVector3f D(FMath::Sin(Phi) * FMath::Cos(Theta), FMath::Sin(Phi) * FMath::Sin(Theta), FMath::Cos(Phi));
		const float N1 = FFrontierTerrain::Noise(D.X * 1.7f + D.Z * 2.3f + 9.f, D.Y * 1.7f - D.Z * 1.1f + 4.f, Seed);
		const float N2 = FFrontierTerrain::Noise(D.X * 4.1f + D.Z * 3.7f + 2.f, D.Y * 4.1f + D.Z * 2.9f, Seed + 7);
		const float R = 1.f + Rough * ((N1 - 0.5f) * 1.5f + (N2 - 0.5f) * 0.5f);
		return Center + FVector3f(D.X * Radius.X, D.Y * Radius.Y, D.Z * Radius.Z) * R;
	};
	const int32 First = Pos.Num();
	const float E = 0.012f;
	const float Tile = FMath::Max(1.f, FMath::RoundToFloat(Radius.X / 45.f));
	for (int32 r = 0; r <= Rings; ++r)
	{
		for (int32 s = 0; s <= Sides; ++s)
		{
			const float U = (float)s / (float)Sides, V = (float)r / (float)Rings;
			const FVector3f P = Point(U, V);
			const float VC = FMath::Clamp(V, 0.03f, 0.97f);
			FVector3f N = FVector3f::CrossProduct(Point(U + E, VC) - Point(U - E, VC), Point(U, VC + E) - Point(U, VC - E)).GetSafeNormal();
			if (FVector3f::DotProduct(N, P - Center) < 0.f) { N = N * -1.f; }
			if (r == 0) { N = FVector3f(0, 0, 1); }
			if (r == Rings) { N = FVector3f(0, 0, -1); }
			Vert(P, N, FVector2f(U * 2.f * Tile, V * Tile), Tint);
		}
	}
	for (int32 r = 0; r < Rings; ++r)
	{
		for (int32 s = 0; s < Sides; ++s)
		{
			const int32 V = First + r * (Sides + 1) + s;
			if (r > 0) { Tri(Mat, V, V + 1, V + Sides + 2); }
			if (r < Rings - 1) { Tri(Mat, V, V + Sides + 2, V + Sides + 1); }
		}
	}
}

void FFrontierGeo::Card(EFrontierMat Mat, const FVector3f& Root, const FVector3f& Dir, const FVector3f& Side, float Length, float Width, float Droop, const FVector3f& Normal, const FLinearColor& Tint, int32 Segments)
{
	const int32 First = Pos.Num();
	for (int32 i = 0; i <= Segments; ++i)
	{
		const float T = (float)i / (float)Segments;
		const FVector3f C = Root + Dir * (Length * T) + FVector3f(0, 0, -Droop * T * T);
		// Unten dunkler: wirkt wie Eigenschatten im Inneren der Pflanze.
		const float Shade = 0.55f + 0.45f * T;
		const FLinearColor Color(Tint.R * Shade, Tint.G * Shade, Tint.B * Shade, T);
		Vert(C - Side * (Width * 0.5f), Normal, FVector2f(0.f, 1.f - T), Color);
		Vert(C + Side * (Width * 0.5f), Normal, FVector2f(1.f, 1.f - T), Color);
	}
	for (int32 i = 0; i < Segments; ++i)
	{
		const int32 V = First + i * 2;
		Tri(Mat, V, V + 1, V + 3);
		Tri(Mat, V, V + 3, V + 2);
	}
}

void FFrontierGeo::CollideBox(const FVector& Min, const FVector& Max)
{
	FBoxShape B;
	B.Center = (Min + Max) * 0.5;
	B.Half = (Max - Min) * 0.5;
	B.AxisX = FVector(1, 0, 0);
	B.AxisY = FVector(0, 1, 0);
	Boxes.Add(B);
}

int32 FFrontierGeo::NumTris() const
{
	int32 N = 0;
	for (const TArray<int32>& T : Tris) { N += T.Num() / 3; }
	return N;
}
