#include "FrontierDatabase.h"

// ---------------------------------------------------------------- Inventar

void FFrontierInventory::Init(int32 NumSlots)
{
	Slots.Reset();
	Slots.SetNum(NumSlots);
}

int32 FFrontierInventory::CountOf(FName Item) const
{
	int32 Total = 0;
	for (const FFrontierStack& S : Slots)
	{
		if (S.Count > 0 && S.Item == Item) { Total += S.Count; }
	}
	return Total;
}

int32 FFrontierInventory::Add(FName Item, int32 Count)
{
	const FFrontierItemDef* Def = FFrontierDatabase::Get().FindItem(Item);
	if (!Def || Count <= 0) { return Count; }

	// Erst vorhandene Stapel auffuellen, dann freie Plaetze benutzen.
	for (int32 Pass = 0; Pass < 2 && Count > 0; ++Pass)
	{
		for (FFrontierStack& S : Slots)
		{
			if (Count <= 0) { break; }
			const bool bMatch = Pass == 0 ? (!S.IsEmpty() && S.Item == Item) : S.IsEmpty();
			if (!bMatch) { continue; }
			if (S.IsEmpty()) { S.Item = Item; S.Count = 0; }
			const int32 Moved = FMath::Min(Count, Def->MaxStack - S.Count);
			if (Moved > 0) { S.Count += Moved; Count -= Moved; }
		}
	}
	return Count;
}

bool FFrontierInventory::CanFit(FName Item, int32 Count) const
{
	FFrontierInventory Copy = *this;
	return Copy.Add(Item, Count) == 0;
}

bool FFrontierInventory::Remove(FName Item, int32 Count)
{
	if (Count <= 0) { return true; }
	if (CountOf(Item) < Count) { return false; }
	for (int32 i = Slots.Num() - 1; i >= 0 && Count > 0; --i)
	{
		FFrontierStack& S = Slots[i];
		if (S.IsEmpty() || S.Item != Item) { continue; }
		const int32 Taken = FMath::Min(Count, S.Count);
		S.Count -= Taken;
		Count -= Taken;
		if (S.Count <= 0) { S = FFrontierStack(); }
	}
	return true;
}

void FFrontierInventory::MoveSlot(FFrontierInventory& From, int32 FromIndex, FFrontierInventory& To, int32 ToIndex)
{
	if (!From.Slots.IsValidIndex(FromIndex) || !To.Slots.IsValidIndex(ToIndex)) { return; }
	FFrontierStack& A = From.Slots[FromIndex];
	FFrontierStack& B = To.Slots[ToIndex];
	if (&A == &B || A.IsEmpty()) { return; }

	if (!B.IsEmpty() && A.Item == B.Item)
	{
		const FFrontierItemDef* Def = FFrontierDatabase::Get().FindItem(A.Item);
		const int32 Moved = FMath::Clamp((Def ? Def->MaxStack : 1) - B.Count, 0, A.Count);
		B.Count += Moved;
		A.Count -= Moved;
		if (A.Count <= 0) { A = FFrontierStack(); }
		return;
	}
	const FFrontierStack Temp = A;
	A = B;
	B = Temp;
}

// ---------------------------------------------------------------- Fortschritt

int32 FFrontierProgress::XPForNext(int32 InLevel)
{
	return 50 + 50 * InLevel;
}

int32 FFrontierProgress::AddXP(int32 Amount, TArray<FName>& NewUnlocks)
{
	int32 Gained = 0;
	XP += FMath::Max(0, Amount);
	while (XP >= XPForNext(Level))
	{
		XP -= XPForNext(Level);
		++Level;
		++Gained;
	}
	if (Gained > 0) { RefreshUnlocks(NewUnlocks); }
	return Gained;
}

void FFrontierProgress::RefreshUnlocks(TArray<FName>& NewUnlocks)
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	for (const FFrontierRecipe& R : DB.Recipes)
	{
		if (R.UnlockLevel <= Level && !Unlocked.Contains(R.Id)) { Unlocked.Add(R.Id); NewUnlocks.Add(R.Id); }
	}
	for (const FFrontierBuildDef& B : DB.Builds)
	{
		if (B.UnlockLevel <= Level && !Unlocked.Contains(B.Id)) { Unlocked.Add(B.Id); NewUnlocks.Add(B.Id); }
	}
}

// ---------------------------------------------------------------- Datenbank

const FFrontierDatabase& FFrontierDatabase::Get()
{
	static const FFrontierDatabase Instance;
	return Instance;
}

static FFrontierCost Need(const TCHAR* Item, int32 Count)
{
	FFrontierCost C;
	C.Item = FName(Item);
	C.Count = Count;
	return C;
}

FFrontierDatabase::FFrontierDatabase()
{
	// ---- Gegenstaende
	auto Item = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Info, int32 MaxStack, int32 XP) -> FFrontierItemDef&
	{
		FFrontierItemDef D;
		D.Id = FName(Id);
		D.Name = Name;
		D.Info = Info;
		D.MaxStack = MaxStack;
		D.GatherXP = XP;
		Items.Add(D);
		return Items.Last();
	};
	Item(TEXT("Wood"), TEXT("Holz"), TEXT("Stammstück von einem gefällten Baum"), 50, 2);
	Item(TEXT("Stone"), TEXT("Stein"), TEXT("Handlicher Stein für Werkzeuge und Fundamente"), 50, 2);
	Item(TEXT("Branch"), TEXT("Ast"), TEXT("Kleiner Ast vom Waldboden"), 50, 1);
	Item(TEXT("Fiber"), TEXT("Pflanzenfaser"), TEXT("Zum Binden von Werkzeugen und Dächern"), 50, 1);
	Item(TEXT("Berry"), TEXT("Beeren"), TEXT("Rechtsklick: essen, füllt die Ausdauer"), 30, 1);
	Item(TEXT("Plank"), TEXT("Holzplanke"), TEXT("Wichtigstes Baumaterial"), 100, 0);
	Item(TEXT("Pinecone"), TEXT("Tannenzapfen"), TEXT("Rohstoff für spätere Rezepte"), 50, 1);
	Item(TEXT("Mushroom"), TEXT("Pilz"), TEXT("Rechtsklick: essen, füllt etwas Ausdauer"), 30, 1);
	{
		FFrontierItemDef& T = Item(TEXT("StoneHatchet"), TEXT("Steinbeil"), TEXT("Leicht und schnell, fällt Bäume langsam"), 1, 0);
		T.TreeDamage = 14.f; T.RockDamage = 4.f; T.SwingTime = 0.65f;
	}
	{
		FFrontierItemDef& T = Item(TEXT("StoneAxe"), TEXT("Steinaxt"), TEXT("Schwer, fällt Bäume deutlich schneller"), 1, 0);
		T.TreeDamage = 30.f; T.RockDamage = 6.f; T.SwingTime = 0.85f;
	}
	{
		FFrontierItemDef& T = Item(TEXT("WoodHammer"), TEXT("Holzhammer"), TEXT("Zerlegt große Felsen, baut schneller, reißt mit X ab"), 1, 0);
		T.TreeDamage = 2.f; T.RockDamage = 20.f; T.SwingTime = 0.75f;
	}
	Item(TEXT("CampKit"), TEXT("Lagerplatz"), TEXT("Im Baumodus (B) aufstellen"), 5, 0);
	Item(TEXT("WorkbenchKit"), TEXT("Werkbank"), TEXT("Im Baumodus (B) aufstellen"), 5, 0);

	// ---- Rezepte
	auto Recipe = [this](const TCHAR* Id, const TCHAR* Output, int32 Count, int32 Level, int32 XP) -> FFrontierRecipe&
	{
		FFrontierRecipe R;
		R.Id = FName(Id);
		R.Output = FName(Output);
		R.OutputCount = Count;
		R.UnlockLevel = Level;
		R.XP = XP;
		Recipes.Add(R);
		return Recipes.Last();
	};
	Recipe(TEXT("R.StoneHatchet"), TEXT("StoneHatchet"), 1, 1, 20).Cost = { Need(TEXT("Branch"), 2), Need(TEXT("Stone"), 2), Need(TEXT("Fiber"), 3) };
	{
		FFrontierRecipe& R = Recipe(TEXT("R.Plank"), TEXT("Plank"), 4, 1, 2);
		R.Cost = { Need(TEXT("Wood"), 1) };
		R.WorkbenchBonus = 2;
	}
	Recipe(TEXT("R.WoodHammer"), TEXT("WoodHammer"), 1, 1, 20).Cost = { Need(TEXT("Branch"), 2), Need(TEXT("Wood"), 1), Need(TEXT("Fiber"), 2) };
	Recipe(TEXT("R.Camp"), TEXT("CampKit"), 1, 1, 15).Cost = { Need(TEXT("Stone"), 5), Need(TEXT("Branch"), 4), Need(TEXT("Wood"), 2) };
	Recipe(TEXT("R.StoneAxe"), TEXT("StoneAxe"), 1, 2, 30).Cost = { Need(TEXT("Branch"), 3), Need(TEXT("Stone"), 4), Need(TEXT("Fiber"), 5) };
	Recipe(TEXT("R.Workbench"), TEXT("WorkbenchKit"), 1, 2, 30).Cost = { Need(TEXT("Plank"), 8), Need(TEXT("Wood"), 2), Need(TEXT("Stone"), 4) };

	// ---- Bauteile (Raster 300 cm, Geschosshoehe 300 cm)
	auto Build = [this](const TCHAR* Id, const TCHAR* Name, const TCHAR* Info, EFrontierSnap Snap, FVector Center, FVector Half, int32 Level, int32 XP) -> FFrontierBuildDef&
	{
		FFrontierBuildDef D;
		D.Id = FName(Id);
		D.Name = Name;
		D.Info = Info;
		D.Snap = Snap;
		D.Center = Center;
		D.Half = Half;
		D.UnlockLevel = Level;
		D.XP = XP;
		Builds.Add(D);
		return Builds.Last();
	};
	Build(TEXT("Foundation"), TEXT("Fundament"), TEXT("Basis für jedes Haus"), EFrontierSnap::Foundation, FVector(0, 0, -60), FVector(150, 150, 60), 1, 8).Cost = { Need(TEXT("Wood"), 2), Need(TEXT("Stone"), 3) };
	Build(TEXT("Wall"), TEXT("Holzwand"), TEXT("Rastet an Fundament, Boden oder Wand ein"), EFrontierSnap::Wall, FVector(0, 0, 150), FVector(150, 10, 150), 1, 6).Cost = { Need(TEXT("Plank"), 5) };
	{
		FFrontierBuildDef& D = Build(TEXT("DoorWall"), TEXT("Wand mit Tür"), TEXT("E öffnet und schließt die Tür"), EFrontierSnap::Wall, FVector(0, 0, 150), FVector(150, 10, 150), 1, 8);
		D.Cost = { Need(TEXT("Plank"), 6), Need(TEXT("Fiber"), 1) };
		D.bDoor = true;
		D.Hinge = FVector(-50, 0, 0);
	}
	Build(TEXT("Floor"), TEXT("Holzboden"), TEXT("Zwischendecke für ein weiteres Stockwerk"), EFrontierSnap::Floor, FVector(0, 0, -10), FVector(150, 150, 10), 1, 6).Cost = { Need(TEXT("Plank"), 4) };
	Build(TEXT("Roof"), TEXT("Dach"), TEXT("Schräge, zwei gegenüber ergeben einen First"), EFrontierSnap::Roof, FVector(0, 0, 85), FVector(150, 150, 75), 1, 8).Cost = { Need(TEXT("Plank"), 4), Need(TEXT("Fiber"), 2) };
	{
		FFrontierBuildDef& D = Build(TEXT("Camp"), TEXT("Lagerplatz"), TEXT("Feuerstelle: Licht, Rasten und Speichern mit E"), EFrontierSnap::Free, FVector(0, 0, 30), FVector(75, 75, 35), 1, 15);
		D.Cost = { Need(TEXT("CampKit"), 1) };
		D.bCampfire = true;
	}
	Build(TEXT("WindowWall"), TEXT("Wand mit Fenster"), TEXT("Lässt Tageslicht ins Haus"), EFrontierSnap::Wall, FVector(0, 0, 150), FVector(150, 10, 150), 2, 8).Cost = { Need(TEXT("Plank"), 5), Need(TEXT("Branch"), 1) };
	Build(TEXT("Gable"), TEXT("Giebel"), TEXT("Schließt das Dreieck unter dem Dach"), EFrontierSnap::Gable, FVector(0, 0, 75), FVector(150, 10, 75), 2, 5).Cost = { Need(TEXT("Plank"), 3) };
	Build(TEXT("Fence"), TEXT("Zaun"), TEXT("Rastet an anderen Zäunen ein"), EFrontierSnap::Fence, FVector(0, 0, 45), FVector(150, 10, 75), 2, 4).Cost = { Need(TEXT("Wood"), 1), Need(TEXT("Branch"), 2) };
	{
		FFrontierBuildDef& D = Build(TEXT("Workbench"), TEXT("Werkbank"), TEXT("In der Nähe geben Planken mehr Ertrag"), EFrontierSnap::Free, FVector(0, 0, 50), FVector(95, 45, 50), 2, 20);
		D.Cost = { Need(TEXT("WorkbenchKit"), 1) };
		D.bWorkbench = true;
	}
	Build(TEXT("Stairs"), TEXT("Treppe"), TEXT("Führt ein Stockwerk nach oben"), EFrontierSnap::Stairs, FVector(0, 0, 150), FVector(75, 150, 150), 3, 10).Cost = { Need(TEXT("Plank"), 8) };
	{
		FFrontierBuildDef& D = Build(TEXT("Gate"), TEXT("Tor"), TEXT("Breiter Durchgang im Zaun, E öffnet"), EFrontierSnap::Fence, FVector(0, 0, 80), FVector(150, 12, 110), 3, 10);
		D.Cost = { Need(TEXT("Wood"), 2), Need(TEXT("Plank"), 4) };
		D.bDoor = true;
		D.Hinge = FVector(-125, 0, 0);
	}
	{
		FFrontierBuildDef& D = Build(TEXT("Cabin"), TEXT("Kleines Holzhaus"), TEXT("Fertiges Haus in einem Schritt"), EFrontierSnap::Free, FVector(0, 0, 175), FVector(250, 200, 235), 3, 60);
		D.Cost = { Need(TEXT("Wood"), 10), Need(TEXT("Plank"), 30), Need(TEXT("Stone"), 10), Need(TEXT("Fiber"), 8) };
		D.bDoor = true;
		D.Hinge = FVector(-50, -200, 0);
	}
	{
		FFrontierBuildDef& D = Build(TEXT("Storehouse"), TEXT("Lagerhaus"), TEXT("24 Lagerplätze, Zugriff mit E"), EFrontierSnap::Free, FVector(0, 0, 125), FVector(180, 140, 185), 4, 50);
		D.Cost = { Need(TEXT("Wood"), 8), Need(TEXT("Plank"), 20), Need(TEXT("Stone"), 8) };
		D.StorageSlots = 24;
	}
	// Naechste Phase: Wohnhaus, Werkstatt, Bauernhof, Brunnen, Strasse, Marktplatz
	// -> hier einen Build(...)-Eintrag ergaenzen und in FrontierModels.cpp das Modell bauen.

	// ---- Ziele (gefuehrter Einstieg)
	auto Goal = [this](const TCHAR* Text, const TCHAR* Counter, int32 Needed)
	{
		FFrontierObjective O;
		O.Text = Text;
		O.Counter = FName(Counter);
		O.Needed = Needed;
		Objectives.Add(O);
	};
	Goal(TEXT("Hebe Äste vom Waldboden auf (E)"), TEXT("Gather.Branch"), 4);
	Goal(TEXT("Sammle kleine Steine (E)"), TEXT("Gather.Stone"), 4);
	Goal(TEXT("Sammle Pflanzenfasern (E)"), TEXT("Gather.Fiber"), 5);
	Goal(TEXT("Stelle ein Steinbeil her (I)"), TEXT("Craft.StoneHatchet"), 1);
	Goal(TEXT("Beil auswählen (1-8) und Bäume fällen (linke Maustaste)"), TEXT("Fell"), 1);
	Goal(TEXT("Sammle die Stammstücke ein (E)"), TEXT("Gather.Wood"), 6);
	Goal(TEXT("Säge Holzplanken (I)"), TEXT("Craft.Plank"), 12);
	Goal(TEXT("Setze ein Fundament auf eine Lichtung (B)"), TEXT("Build.Foundation"), 1);
	Goal(TEXT("Baue drei Wände auf das Fundament"), TEXT("Build.Wall"), 3);
	Goal(TEXT("Baue eine Wand mit Tür"), TEXT("Build.DoorWall"), 1);
	Goal(TEXT("Setze ein Dach auf die Wände"), TEXT("Build.Roof"), 1);
	Goal(TEXT("Stelle einen Lagerplatz auf (erst herstellen, dann B)"), TEXT("Build.Camp"), 1);
	Goal(TEXT("Stelle eine Werkbank auf"), TEXT("Build.Workbench"), 1);
	Goal(TEXT("Errichte ein kleines Holzhaus"), TEXT("Build.Cabin"), 1);
	Goal(TEXT("Errichte ein Lagerhaus für dein Dorf"), TEXT("Build.Storehouse"), 1);
}

const FFrontierItemDef* FFrontierDatabase::FindItem(FName Id) const
{
	for (const FFrontierItemDef& D : Items) { if (D.Id == Id) { return &D; } }
	return nullptr;
}

const FFrontierRecipe* FFrontierDatabase::FindRecipe(FName Id) const
{
	for (const FFrontierRecipe& D : Recipes) { if (D.Id == Id) { return &D; } }
	return nullptr;
}

const FFrontierBuildDef* FFrontierDatabase::FindBuild(FName Id) const
{
	for (const FFrontierBuildDef& D : Builds) { if (D.Id == Id) { return &D; } }
	return nullptr;
}

FString FFrontierDatabase::NameOf(FName Id) const
{
	if (const FFrontierBuildDef* B = FindBuild(Id)) { return B->Name; }
	if (const FFrontierRecipe* R = FindRecipe(Id)) { return NameOf(R->Output); }
	if (const FFrontierItemDef* I = FindItem(Id)) { return I->Name; }
	return Id.ToString();
}

bool FFrontierDatabase::CanPay(const FFrontierInventory& Inv, const TArray<FFrontierCost>& Cost)
{
	for (const FFrontierCost& C : Cost) { if (Inv.CountOf(C.Item) < C.Count) { return false; } }
	return true;
}

bool FFrontierDatabase::Pay(FFrontierInventory& Inv, const TArray<FFrontierCost>& Cost)
{
	if (!CanPay(Inv, Cost)) { return false; }
	for (const FFrontierCost& C : Cost) { Inv.Remove(C.Item, C.Count); }
	return true;
}

bool FFrontierDatabase::Craft(FFrontierInventory& Inv, const FFrontierRecipe& Recipe, bool bNearWorkbench)
{
	FFrontierInventory Copy = Inv;
	if (!Pay(Copy, Recipe.Cost)) { return false; }
	if (Copy.Add(Recipe.Output, Recipe.OutputCount + (bNearWorkbench ? Recipe.WorkbenchBonus : 0)) > 0) { return false; }
	Inv = Copy;
	return true;
}
