#include "FrontierBuilding.h"

namespace
{
	struct FBox2
	{
		FVector2D Center, AxisX, AxisY;
		double HX = 0, HY = 0, MinZ = 0, MaxZ = 0;
	};

	FVector RotZ(const FVector& V, double YawDeg)
	{
		const double R = FMath::DegreesToRadians(YawDeg);
		const double C = FMath::Cos(R), S = FMath::Sin(R);
		return FVector(V.X * C - V.Y * S, V.X * S + V.Y * C, V.Z);
	}

	/** Toleranz: 14 cm, bei duennen Teilen die halbe Dicke. */
	double Shrunk(double Half) { return Half - FMath::Min(14.0, Half * 0.5); }

	FBox2 MakeBox(const FFrontierBuildDef& D, const FVector& Loc, double Yaw, bool bShrink)
	{
		FBox2 B;
		const FVector C = Loc + RotZ(D.Center, Yaw);
		const FVector X = RotZ(FVector(1, 0, 0), Yaw), Y = RotZ(FVector(0, 1, 0), Yaw);
		B.Center = FVector2D(C.X, C.Y);
		B.AxisX = FVector2D(X.X, X.Y);
		B.AxisY = FVector2D(Y.X, Y.Y);
		B.HX = bShrink ? Shrunk(D.Half.X) : D.Half.X;
		B.HY = bShrink ? Shrunk(D.Half.Y) : D.Half.Y;
		const double HZ = bShrink ? Shrunk(D.Half.Z) : D.Half.Z;
		B.MinZ = C.Z - HZ;
		B.MaxZ = C.Z + HZ;
		return B;
	}

	double Dot2(const FVector2D& A, const FVector2D& B) { return A.X * B.X + A.Y * B.Y; }

	bool BoxesOverlap(const FBox2& A, const FBox2& B)
	{
		if (A.MaxZ <= B.MinZ || B.MaxZ <= A.MinZ) { return false; }
		const FVector2D D(B.Center.X - A.Center.X, B.Center.Y - A.Center.Y);
		const FVector2D Axes[4] = { A.AxisX, A.AxisY, B.AxisX, B.AxisY };
		for (const FVector2D& L : Axes)
		{
			const double RA = A.HX * FMath::Abs(Dot2(A.AxisX, L)) + A.HY * FMath::Abs(Dot2(A.AxisY, L));
			const double RB = B.HX * FMath::Abs(Dot2(B.AxisX, L)) + B.HY * FMath::Abs(Dot2(B.AxisY, L));
			if (FMath::Abs(Dot2(D, L)) >= RA + RB) { return false; }
		}
		return true;
	}

	struct FCandidate
	{
		FVector Location;
		double Yaw = 0;
		/** Punkt, auf den der Spieler zielt, um diesen Platz zu waehlen. */
		FVector Anchor;
	};

	void AddCandidates(const FFrontierBuildDef& New, const FFrontierBuildDef& Host, const FFrontierPiece& P, double UserYaw, TArray<FCandidate>& Out)
	{
		const double Turn = FMath::RoundToDouble((UserYaw - P.Yaw) / 90.0) * 90.0; // Nutzerdrehung relativ zum Nachbarn
		auto Add = [&](const FVector& Local, double LocalYaw, const FVector& AnchorLocal)
		{
			FCandidate C;
			C.Location = P.Location + RotZ(Local, P.Yaw);
			C.Yaw = P.Yaw + LocalYaw;
			C.Anchor = P.Location + RotZ(AnchorLocal, P.Yaw);
			Out.Add(C);
		};
		const FVector Sides[4] = { FVector(300, 0, 0), FVector(-300, 0, 0), FVector(0, 300, 0), FVector(0, -300, 0) };
		const bool bSlab = Host.Snap == EFrontierSnap::Foundation || Host.Snap == EFrontierSnap::Floor;

		switch (New.Snap)
		{
		case EFrontierSnap::Foundation:
			if (Host.Snap == EFrontierSnap::Foundation) { for (const FVector& S : Sides) { Add(S, 0, S * 0.75); } }
			break;
		case EFrontierSnap::Floor:
			if (Host.Snap == EFrontierSnap::Floor) { for (const FVector& S : Sides) { Add(S, 0, S * 0.75); } }
			if (Host.Snap == EFrontierSnap::Wall)
			{
				Add(FVector(0, 150, 300), 0, FVector(0, 60, 270));
				Add(FVector(0, -150, 300), 0, FVector(0, -60, 270));
			}
			break;
		case EFrontierSnap::Wall:
			if (bSlab)
			{
				// Um 180 Grad gedreht waehlbar, damit Tueren in beide Richtungen aufgehen.
				const double Flip = FMath::Abs(FMath::RoundToInt(Turn / 90.0)) % 4 >= 2 ? 180 : 0;
				Add(FVector(0, 150, 0), 0 + Flip, FVector(0, 140, 60));
				Add(FVector(0, -150, 0), 0 + Flip, FVector(0, -140, 60));
				Add(FVector(150, 0, 0), 90 + Flip, FVector(140, 0, 60));
				Add(FVector(-150, 0, 0), 90 + Flip, FVector(-140, 0, 60));
			}
			if (Host.Snap == EFrontierSnap::Wall) { Add(FVector(0, 0, 300), 0, FVector(0, 0, 340)); }
			break;
		case EFrontierSnap::Roof:
			if (Host.Snap == EFrontierSnap::Wall)
			{
				Add(FVector(0, 150, 300), Turn, FVector(0, 60, 290));
				Add(FVector(0, -150, 300), Turn, FVector(0, -60, 290));
			}
			if (Host.Snap == EFrontierSnap::Roof)
			{
				Add(FVector(300, 0, 0), 0, FVector(210, 0, 75));
				Add(FVector(-300, 0, 0), 0, FVector(-210, 0, 75));
				Add(FVector(0, 300, 0), 180, FVector(0, 210, 120));
				Add(FVector(0, 300, 150), 0, FVector(0, 190, 220));
			}
			break;
		case EFrontierSnap::Gable:
			if (Host.Snap == EFrontierSnap::Wall) { Add(FVector(0, 0, 300), FMath::Fmod(FMath::Abs(Turn), 360.0) >= 180 ? 180 : 0, FVector(0, 0, 330)); }
			if (Host.Snap == EFrontierSnap::Roof)
			{
				Add(FVector(150, 0, 0), 90, FVector(150, 30, 40));
				Add(FVector(-150, 0, 0), 90, FVector(-150, 30, 40));
			}
			break;
		case EFrontierSnap::Stairs:
			if (bSlab) { Add(FVector(0, 0, 0), Turn, FVector(0, 0, 20)); }
			break;
		case EFrontierSnap::Fence:
			if (Host.Snap == EFrontierSnap::Fence)
			{
				Add(FVector(300, 0, 0), 0, FVector(260, 0, 40));
				Add(FVector(-300, 0, 0), 0, FVector(-260, 0, 40));
				for (int32 SX = -1; SX <= 1; SX += 2)
				{
					for (int32 SY = -1; SY <= 1; SY += 2) { Add(FVector(150 * SX, 150 * SY, 0), 90, FVector(150 * SX, 130 * SY, 40)); }
				}
			}
			break;
		case EFrontierSnap::Free:
			break;
		}
	}
}

bool FFrontierBuildRules::Overlaps(const FFrontierBuildDef& A, const FVector& LocA, float YawA, const FFrontierBuildDef& B, const FVector& LocB, float YawB)
{
	return BoxesOverlap(MakeBox(A, LocA, YawA, true), MakeBox(B, LocB, YawB, true));
}

bool FFrontierBuildRules::HitsCircle(const FFrontierBuildDef& Def, const FVector& Loc, float Yaw, const FVector& Center, float Radius, float Height)
{
	const FBox2 B = MakeBox(Def, Loc, Yaw, true);
	if (Center.Z > B.MaxZ || Center.Z + Height < B.MinZ) { return false; }
	const FVector2D D(Center.X - B.Center.X, Center.Y - B.Center.Y);
	const double DX = FMath::Max(0.0, FMath::Abs(Dot2(D, B.AxisX)) - B.HX);
	const double DY = FMath::Max(0.0, FMath::Abs(Dot2(D, B.AxisY)) - B.HY);
	return DX * DX + DY * DY < (double)Radius * Radius;
}

bool FFrontierBuildRules::CarriesSomething(int32 Index, const TArray<FFrontierPiece>& Pieces)
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	const FFrontierBuildDef* Def = DB.FindBuild(Pieces[Index].Id);
	if (!Def) { return false; }
	FBox2 Mine = MakeBox(*Def, Pieces[Index].Location, Pieces[Index].Yaw, false);
	Mine.HX += 5; Mine.HY += 5;
	const double Top = Mine.MaxZ;
	Mine.MinZ = Top - 40;
	Mine.MaxZ = Top + 40;
	for (int32 i = 0; i < Pieces.Num(); ++i)
	{
		const FFrontierBuildDef* Other = i == Index ? nullptr : DB.FindBuild(Pieces[i].Id);
		if (!Other) { continue; }
		const FBox2 Box = MakeBox(*Other, Pieces[i].Location, Pieces[i].Yaw, true);
		const double Base = Pieces[i].Location.Z;
		// "Darauf" heisst: Unterkante liegt auf unserer Oberkante. Zwischendecken schliessen buendig ab.
		if (FMath::Abs(Base - Top) < 12 && BoxesOverlap(Mine, Box)) { return true; }
	}
	return false;
}

FFrontierPlacement FFrontierBuildRules::Compute(const FFrontierBuildDef& Def, const FFrontierPlaceQuery& Q,
	const TArray<FFrontierPiece>& Pieces, const FFrontierTerrain& Terrain,
	TFunctionRef<bool(const FFrontierBuildDef&, const FVector&, float)> HitsTree)
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	FFrontierPlacement Out;
	Out.Location = Q.AimPoint;
	Out.Yaw = Q.UserYaw;

	auto HitsPiece = [&](const FVector& Loc, float Yaw)
	{
		for (const FFrontierPiece& P : Pieces)
		{
			if (FVector::DistSquared(P.Location, Loc) > FMath::Square(1300.0)) { continue; }
			const FFrontierBuildDef* Other = DB.FindBuild(P.Id);
			if (Other && Overlaps(Def, Loc, Yaw, *Other, P.Location, P.Yaw)) { return true; }
		}
		return false;
	};

	// ---- 1. Besten Einrastpunkt suchen, belegte Plaetze ueberspringen.
	double BestScore = 260.0;
	for (const FFrontierPiece& P : Pieces)
	{
		if (Def.Snap == EFrontierSnap::Free || FVector::DistSquared(P.Location, Q.AimPoint) > FMath::Square(900.0)) { continue; }
		const FFrontierBuildDef* Host = DB.FindBuild(P.Id);
		if (!Host) { continue; }
		TArray<FCandidate> Candidates;
		AddCandidates(Def, *Host, P, Q.UserYaw, Candidates);
		for (FCandidate& C : Candidates)
		{
			if (Def.Snap == EFrontierSnap::Fence) { C.Location.Z = Terrain.HeightAt((float)C.Location.X, (float)C.Location.Y); C.Anchor.Z = C.Location.Z + 40; }
			const FVector ToAnchor = C.Anchor - Q.RayStart;
			const double Along = FMath::Max(0.0, FVector::DotProduct(ToAnchor, Q.RayDir));
			const double RayDist = (ToAnchor - Q.RayDir * Along).Size();
			const double Score = 0.55 * FVector::Dist(C.Anchor, Q.AimPoint) + 0.45 * RayDist;
			if (Score >= BestScore || HitsPiece(C.Location, (float)C.Yaw)) { continue; }
			BestScore = Score;
			Out.Location = C.Location;
			Out.Yaw = (float)FMath::Fmod(C.Yaw + 720.0, 360.0);
			Out.bSnapped = true;
		}
	}

	// ---- 2. Frei auf den Boden stellen, wenn das Bauteil das erlaubt.
	const bool bGroundPiece = Def.Snap == EFrontierSnap::Foundation || Def.Snap == EFrontierSnap::Fence || Def.Snap == EFrontierSnap::Free;
	const bool bHasFooting = Def.Snap == EFrontierSnap::Foundation || Def.Half.X > 160;
	float MinGround = 1.e9f, MaxGround = -1.e9f;
	auto Measure = [&]()
	{
		MinGround = 1.e9f; MaxGround = -1.e9f;
		for (int32 X = -1; X <= 1; ++X)
		{
			for (int32 Y = -1; Y <= 1; ++Y)
			{
				const FVector W = Out.Location + RotZ(FVector(Def.Center.X + Def.Half.X * X, Def.Center.Y + Def.Half.Y * Y, 0), Out.Yaw);
				const float H = Terrain.HeightAt((float)W.X, (float)W.Y);
				MinGround = FMath::Min(MinGround, H);
				MaxGround = FMath::Max(MaxGround, H);
			}
		}
	};
	Measure();
	bool bOnSlab = false;
	if (!Out.bSnapped)
	{
		if (!bGroundPiece) { Out.Error = EFrontierPlaceError::NeedsSupport; return Out; }
		const float Ground = Terrain.HeightAt((float)Q.AimPoint.X, (float)Q.AimPoint.Y);
		if (bHasFooting) { Out.Location.Z = MaxGround + 12.f; }
		else if (Def.Snap == EFrontierSnap::Free && Q.AimPoint.Z > Ground + 12.f) { bOnSlab = true; } // z. B. Werkbank auf dem Hausboden
		else { Out.Location.Z = Ground; }
	}

	// ---- 3. Pruefen
	if (FMath::Abs(Out.Location.X) > FFrontierTerrain::PlayHalf - 300.0 || FMath::Abs(Out.Location.Y) > FFrontierTerrain::PlayHalf - 300.0) { Out.Error = EFrontierPlaceError::Border; }
	else if (HitsPiece(Out.Location, Out.Yaw)) { Out.Error = EFrontierPlaceError::Overlap; }
	else if (HitsTree(Def, Out.Location, Out.Yaw)) { Out.Error = EFrontierPlaceError::Tree; }
	else if (HitsCircle(Def, Out.Location, Out.Yaw, Q.PlayerFeet, 30.f, 170.f)) { Out.Error = EFrontierPlaceError::Player; }
	else if (bGroundPiece && !bOnSlab && MinGround < FFrontierTerrain::WaterZ + 25.f) { Out.Error = EFrontierPlaceError::Water; }
	else if (bHasFooting && (MaxGround > Out.Location.Z + 3.0 || MinGround < Out.Location.Z - 118.0)) { Out.Error = EFrontierPlaceError::Slope; }
	else if (bGroundPiece && !bHasFooting && !bOnSlab && MaxGround - MinGround > (Def.Snap == EFrontierSnap::Fence ? 130.f : 45.f)) { Out.Error = EFrontierPlaceError::Slope; }
	return Out;
}

FString FFrontierBuildRules::ErrorText(EFrontierPlaceError Error)
{
	switch (Error)
	{
	case EFrontierPlaceError::NeedsSupport: return TEXT("Braucht ein Fundament, eine Wand oder einen Boden");
	case EFrontierPlaceError::Overlap: return TEXT("Hier steht schon etwas");
	case EFrontierPlaceError::Tree: return TEXT("Ein Baum oder Fels ist im Weg");
	case EFrontierPlaceError::Slope: return TEXT("Der Boden ist zu uneben");
	case EFrontierPlaceError::Water: return TEXT("Zu nah am Wasser");
	case EFrontierPlaceError::Border: return TEXT("Zu nah am Kartenrand");
	case EFrontierPlaceError::Player: return TEXT("Du stehst im Weg");
	default: return FString();
	}
}
