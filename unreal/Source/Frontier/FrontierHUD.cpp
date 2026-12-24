#include "FrontierHUD.h"
#include "FrontierAssets.h"
#include "FrontierCharacter.h"
#include "FrontierDatabase.h"
#include "FrontierWorld.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor Ink(0.012f, 0.016f, 0.013f, 0.90f);
	const FLinearColor Line(0.30f, 0.33f, 0.27f, 0.55f);
	const FLinearColor Paper(0.90f, 0.88f, 0.80f, 1.f);
	const FLinearColor Muted(0.48f, 0.49f, 0.43f, 1.f);
	const FLinearColor Amber(0.88f, 0.46f, 0.08f, 1.f);
	const FLinearColor Moss(0.22f, 0.42f, 0.10f, 1.f);
	const FLinearColor Red(0.75f, 0.12f, 0.06f, 1.f);
	const FLinearColor SlotColor(0.05f, 0.06f, 0.05f, 0.80f);

	FSlateFontInfo FontOf(int32 Size, bool bBold) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }
	FLinearColor Fade(FLinearColor C, float A) { C.A *= A; return C; }
}

// ==================================================================== Zeichenhilfen

void AFrontierHUD::Fill(const FRect& R, const FLinearColor& Color) { DrawRect(Color, R.X * S, R.Y * S, R.W * S, R.H * S); }

void AFrontierHUD::Frame(const FRect& R, const FLinearColor& Color, float T)
{
	Fill({ R.X, R.Y, R.W, T }, Color);
	Fill({ R.X, R.Y + R.H - T, R.W, T }, Color);
	Fill({ R.X, R.Y + T, T, R.H - 2 * T }, Color);
	Fill({ R.X + R.W - T, R.Y + T, T, R.H - 2 * T }, Color);
}

void AFrontierHUD::Panel(const FRect& R)
{
	Fill(R, Ink);
	Frame(R, Line);
}

float AFrontierHUD::TxtWidth(const FString& Text, int32 Size, bool bBold) const
{
	const FSlateFontInfo Font = FontOf(FMath::Max(6, FMath::RoundToInt((float)Size * S)), bBold);
	return (float)FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font).X / S;
}

void AFrontierHUD::Txt(const FString& Text, float X, float Y, int32 Size, const FLinearColor& Color, float Align, bool bBold)
{
	if (Text.IsEmpty()) { return; }
	const float Left = X - (Align > 0.f ? TxtWidth(Text, Size, bBold) * Align : 0.f);
	FCanvasTextItem Item(FVector2D(Left * S, Y * S), FText::FromString(Text), FontOf(FMath::Max(6, FMath::RoundToInt((float)Size * S)), bBold), Color);
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.6f * Color.A));
	Canvas->DrawItem(Item);
}

void AFrontierHUD::Icon(FName Id, const FRect& R, float Alpha)
{
	if (UTexture2D* Tex = Assets->Icon(Id))
	{
		DrawTexture(Tex, R.X * S, R.Y * S, R.W * S, R.H * S, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, Alpha), BLEND_Translucent);
		return;
	}
	// Vor dem ersten Import: Farbfeld mit Anfangsbuchstaben.
	Fill({ R.X + 6, R.Y + 6, R.W - 12, R.H - 12 }, Fade(Moss, 0.6f * Alpha));
	Txt(FFrontierDatabase::Get().NameOf(Id).Left(2), R.X + R.W * 0.5f, R.Y + R.H * 0.5f - 14.f, 16, Paper, 0.5f, true);
}

bool AFrontierHUD::Button(const FString& Label, const FRect& R, bool bEnabled)
{
	const bool bHover = bEnabled && R.Has(Mouse);
	Fill(R, bHover ? Fade(Amber, 0.85f) : SlotColor);
	Frame(R, bHover ? Amber : Line);
	Txt(Label, R.X + R.W * 0.5f, R.Y + R.H * 0.5f - 15.f, 17, !bEnabled ? Muted : (bHover ? FLinearColor(0.02f, 0.02f, 0.02f) : Paper), 0.5f, true);
	const bool bHit = bEnabled && Click(R);
	if (bHit) { Player->PlayUI(FName(TEXT("Click"))); }
	return bHit;
}

void AFrontierHUD::Slot(FFrontierInventory& Inv, int32 Index, const FRect& R, bool bSelected)
{
	if (!Inv.Slots.IsValidIndex(Index)) { return; }
	const bool bMenu = Player->Screen != EFrontierScreen::None;
	const bool bHover = bMenu && R.Has(Mouse);
	const bool bDragged = DragFrom == &Inv && DragSlot == Index;
	Fill(R, bHover ? FLinearColor(0.12f, 0.13f, 0.10f, 0.9f) : SlotColor);
	Frame(R, bSelected ? Amber : Line, bSelected ? 3.f : 2.f);

	const FFrontierStack& Stack = Inv.Slots[Index];
	if (!Stack.IsEmpty())
	{
		Icon(Stack.Item, { R.X + 6, R.Y + 6, R.W - 12, R.H - 12 }, bDragged ? 0.3f : 1.f);
		if (Stack.Count > 1) { Txt(FString::Printf(TEXT("%d"), Stack.Count), R.X + R.W - 8.f, R.Y + R.H - 29.f, 14, Paper, 1.f, true); }
		if (bHover && !DragFrom)
		{
			if (const FFrontierItemDef* Def = FFrontierDatabase::Get().FindItem(Stack.Item)) { Tooltip = Def->Name; TooltipInfo = Def->Info; }
		}
	}
	if (!bHover) { return; }

	if (bRightClicked && !DragFrom && &Inv == &Player->Inventory) { Player->UseItem(Index); return; }
	if (DragFrom)
	{
		const bool bMoved = FVector2D::Distance(DragStart, Mouse) > 14.0;
		if (bClicked || (bReleased && bMoved))
		{
			FFrontierInventory::MoveSlot(*DragFrom, DragSlot, Inv, Index);
			DragFrom = nullptr;
			Player->PlayUI(FName(TEXT("Click")));
			bSlotHandled = true;
			bClicked = false;
		}
	}
	else if (bClicked && !Stack.IsEmpty())
	{
		DragFrom = &Inv;
		DragSlot = Index;
		DragStart = Mouse;
		bSlotHandled = true;
		bClicked = false;
	}
}

void AFrontierHUD::Costs(const TArray<FFrontierCost>& Cost, float X, float Y, bool bRightAlign)
{
	const float Step = 92.f;
	float CX = bRightAlign ? X - Step * (float)Cost.Num() : X;
	for (const FFrontierCost& C : Cost)
	{
		const int32 Have = Player->Inventory.CountOf(C.Item);
		Icon(C.Item, { CX, Y, 34, 34 });
		Txt(FString::Printf(TEXT("%d/%d"), FMath::Min(Have, 999), C.Count), CX + 38.f, Y + 5.f, 13, Have >= C.Count ? Paper : Red, 0.f, true);
		if (FRect{ CX, Y, 34, 34 }.Has(Mouse)) { Tooltip = FFrontierDatabase::Get().NameOf(C.Item); TooltipInfo.Reset(); }
		CX += Step;
	}
}

// ==================================================================== Hauptschleife

void AFrontierHUD::DrawHUD()
{
	Super::DrawHUD();
	Player = Cast<AFrontierCharacter>(GetOwningPawn());
	if (!Canvas || !Player || !Player->GetFrontierWorld()) { return; }
	Assets = Player->GetFrontierWorld()->GetAssets();
	APlayerController* PC = GetOwningPlayerController();
	if (!Assets || !PC) { return; }

	S = FMath::Max(0.3f, (float)Canvas->SizeY / H);
	W = (float)Canvas->SizeX / S;
	float MX = -1.f, MY = -1.f;
	if (PC->GetMousePosition(MX, MY)) { Mouse = FVector2D(MX / S, MY / S); }
	const bool bMenu = Player->Screen != EFrontierScreen::None;
	bClicked = bMenu && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	bReleased = bMenu && PC->WasInputKeyJustReleased(EKeys::LeftMouseButton);
	bRightClicked = bMenu && PC->WasInputKeyJustPressed(EKeys::RightMouseButton);
	bSlotHandled = false;
	Tooltip.Reset();
	TooltipInfo.Reset();
	if (Player->Screen != EFrontierScreen::Inventory && Player->Screen != EFrontierScreen::Storage) { DragFrom = nullptr; }
	if (Player->Screen != EFrontierScreen::Pause) { bConfirmNew = false; }

	DrawPlay();
	switch (Player->Screen)
	{
	case EFrontierScreen::Inventory: DrawInventory(false); break;
	case EFrontierScreen::Storage: DrawInventory(true); break;
	case EFrontierScreen::BuildMenu: DrawBuildMenu(); break;
	case EFrontierScreen::Pause: DrawPause(); break;
	case EFrontierScreen::Help: DrawHelp(); break;
	default: break;
	}
	DrawMessages();

	if (DragFrom && DragFrom->Slots.IsValidIndex(DragSlot) && !DragFrom->Slots[DragSlot].IsEmpty())
	{
		Icon(DragFrom->Slots[DragSlot].Item, { (float)Mouse.X - 32.f, (float)Mouse.Y - 32.f, 64, 64 }, 0.9f);
	}
	else if (!Tooltip.IsEmpty())
	{
		const float TW = FMath::Max(TxtWidth(Tooltip, 16, true), TooltipInfo.IsEmpty() ? 0.f : TxtWidth(TooltipInfo, 13, false)) + 28.f;
		const FRect R = { FMath::Min((float)Mouse.X + 18.f, W - TW - 8.f), (float)Mouse.Y + 18.f, TW, TooltipInfo.IsEmpty() ? 42.f : 68.f };
		Panel(R);
		Txt(Tooltip, R.X + 14.f, R.Y + 7.f, 16, Paper, 0.f, true);
		Txt(TooltipInfo, R.X + 14.f, R.Y + 36.f, 13, Muted);
	}
}

void AFrontierHUD::DrawPlay()
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	const bool bMenu = Player->Screen != EFrontierScreen::None;
	const float CX = W * 0.5f;

	// ---- Level und Uhr
	Fill({ 32, 32, 330, 74 }, Fade(Ink, 0.72f));
	Txt(FString::Printf(TEXT("Level %d"), Player->Progress.Level), 48, 39, 18, Paper, 0.f, true);
	const int32 Need = FFrontierProgress::XPForNext(Player->Progress.Level);
	Txt(FString::Printf(TEXT("%d / %d XP"), Player->Progress.XP, Need), 346, 43, 14, Muted, 1.f);
	Fill({ 48, 78, 298, 8 }, FLinearColor(0.08f, 0.09f, 0.07f, 1.f));
	Fill({ 48, 78, 298.f * FMath::Clamp((float)Player->Progress.XP / (float)Need, 0.f, 1.f), 8 }, Amber);
	Txt(Player->GetFrontierWorld()->ClockText(), W - 40.f, 36, 18, Paper, 1.f, true);
	const int32 Built = Player->GetFrontierWorld()->Pieces.Num();
	if (Built > 0) { Txt(FString::Printf(TEXT("Dorf: %d Bauteile"), Built), W - 40.f, 66, 14, Paper, 1.f); }

	// ---- Aktuelles Ziel
	if (const FFrontierObjective* O = Player->CurrentObjective())
	{
		const FString Count = O->Needed > 1 ? FString::Printf(TEXT("  %d/%d"), FMath::Min(Player->Progress.GetCount(O->Counter), O->Needed), O->Needed) : FString();
		const FString Text = O->Text + Count;
		Fill({ 32, 114, TxtWidth(Text, 16, false) + 36.f, 42 }, Fade(Ink, 0.72f));
		Fill({ 32, 114, 4, 42 }, Amber);
		Txt(Text, 50, 122, 16, Paper);
	}

	// ---- Schnellleiste
	const float SlotW = 76.f, Gap = 8.f;
	const float BarW = AFrontierCharacter::HotbarSlots * (SlotW + Gap) - Gap;
	const float BarY = H - 32.f - SlotW;
	if (!bMenu)
	{
		for (int32 i = 0; i < AFrontierCharacter::HotbarSlots; ++i)
		{
			const FRect R = { CX - BarW * 0.5f + (float)i * (SlotW + Gap), BarY, SlotW, SlotW };
			Slot(Player->Inventory, i, R, i == Player->HotbarIndex);
			Txt(FString::Printf(TEXT("%d"), i + 1), R.X + 7.f, R.Y + 3.f, 12, Muted);
		}
		if (Player->Stamina < 99.5f)
		{
			Fill({ CX - BarW * 0.5f, BarY - 16.f, BarW, 6 }, Fade(Ink, 0.8f));
			Fill({ CX - BarW * 0.5f, BarY - 16.f, BarW * Player->Stamina / 100.f, 6 }, Player->Stamina < 20.f ? Red : FLinearColor(0.55f, 0.72f, 0.28f));
		}
	}
	if (bMenu) { return; }

	// ---- Baumodus
	if (!Player->PlacingId.IsNone())
	{
		const FFrontierBuildDef* Def = DB.FindBuild(Player->PlacingId);
		if (Def)
		{
			const FRect R = { CX - 370.f, BarY - 158.f, 740, 124 };
			Panel(R);
			Txt(Def->Name, R.X + 20.f, R.Y + 12.f, 19, Paper, 0.f, true);
			Costs(Def->Cost, R.X + R.W - 10.f, R.Y + 13.f, true);
			const bool bPay = FFrontierDatabase::CanPay(Player->Inventory, Def->Cost);
			const bool bOk = Player->Placement.Error == EFrontierPlaceError::None && bPay;
			const FString Status = Player->Placement.Error != EFrontierPlaceError::None ? FFrontierBuildRules::ErrorText(Player->Placement.Error)
				: (!bPay ? FString(TEXT("Dir fehlt Material")) : FString(Player->Placement.bSnapped ? TEXT("Eingerastet") : TEXT("Freie Platzierung")));
			Txt(Status, R.X + 20.f, R.Y + 50.f, 16, bOk ? FLinearColor(0.45f, 0.75f, 0.25f) : FLinearColor(0.95f, 0.30f, 0.16f));
			Txt(TEXT("Linksklick bauen    R / Mausrad drehen    Rechtsklick abbrechen    B Auswahl"), R.X + 20.f, R.Y + 86.f, 14, Muted);
		}
	}

	// ---- Fadenkreuz, Hinweis, Restleben
	Fill({ CX - 2.f, H * 0.5f - 2.f, 4, 4 }, FLinearColor(1.f, 1.f, 1.f, 0.8f));
	if (!Player->FocusPrompt.IsEmpty())
	{
		const float TW = TxtWidth(Player->FocusPrompt, 17, true) + 32.f;
		Fill({ CX - TW * 0.5f, H * 0.5f + 42.f, TW, 40 }, Fade(Ink, 0.75f));
		Txt(Player->FocusPrompt, CX, H * 0.5f + 48.f, 17, Paper, 0.5f, true);
	}
	if (Player->TargetHealth >= 0.f && Player->TargetHealth < 0.999f)
	{
		Fill({ CX - 90.f, H * 0.5f + 92.f, 180, 8 }, Fade(Ink, 0.85f));
		Fill({ CX - 90.f, H * 0.5f + 92.f, 180.f * Player->TargetHealth, 8 }, Amber);
	}
}

void AFrontierHUD::DrawMessages()
{
	float Y = 190.f;
	float BigY = 200.f;
	for (const FFrontierMessage& M : Player->Messages)
	{
		const float Life = M.bBig ? 5.f : 3.5f;
		const float A = FMath::Clamp(FMath::Min(M.Age * 6.f + 0.2f, (Life - M.Age) * 2.f), 0.f, 1.f);
		if (M.bBig)
		{
			Txt(M.Text, W * 0.5f, BigY, 38, Fade(Paper, A), 0.5f, true);
			BigY += 60.f;
			continue;
		}
		const float IconW = M.Icon.IsNone() ? 0.f : 40.f;
		const float TW = TxtWidth(M.Text, 16, false) + 30.f + IconW;
		const FRect R = { W - 32.f - TW, Y, TW, 44 };
		Fill(R, Fade(Ink, 0.8f * A));
		if (IconW > 0.f) { Icon(M.Icon, { R.X + 7.f, R.Y + 5.f, 34, 34 }, A); }
		Txt(M.Text, R.X + 15.f + IconW, R.Y + 9.f, 16, Fade(Paper, A));
		Y += 50.f;
	}
}

void AFrontierHUD::DrawInventory(bool bStorage)
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	Fill({ 0, 0, W, H }, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	const float SlotW = 84.f, Gap = 8.f;
	const float GridW = 8.f * (SlotW + Gap) - Gap;
	const FRect Left = { W * 0.5f - 800.f, 170, GridW + 48.f, 560 };
	Panel(Left);
	Txt(TEXT("Inventar"), Left.X + 24.f, Left.Y + 16.f, 24, Paper, 0.f, true);

	const float GX = Left.X + 24.f;
	for (int32 i = AFrontierCharacter::HotbarSlots; i < Player->Inventory.Slots.Num(); ++i)
	{
		const int32 k = i - AFrontierCharacter::HotbarSlots;
		Slot(Player->Inventory, i, { GX + (float)(k % 8) * (SlotW + Gap), Left.Y + 74.f + (float)(k / 8) * (SlotW + Gap), SlotW, SlotW }, false);
	}
	const float HotY = Left.Y + 74.f + 3.f * (SlotW + Gap) + 44.f;
	Txt(TEXT("Schnellleiste"), GX, HotY - 32.f, 15, Muted);
	for (int32 i = 0; i < AFrontierCharacter::HotbarSlots; ++i)
	{
		const FRect R = { GX + (float)i * (SlotW + Gap), HotY, SlotW, SlotW };
		Slot(Player->Inventory, i, R, i == Player->HotbarIndex);
		Txt(FString::Printf(TEXT("%d"), i + 1), R.X + 7.f, R.Y + 3.f, 12, Muted);
	}
	Txt(TEXT("Ziehen verschiebt, außerhalb ablegen wirft weg. Rechtsklick isst Beeren und Pilze."), GX, Left.Y + Left.H - 40.f, 13, Muted);

	const FRect Right = { Left.X + Left.W + 24.f, 170, 1600.f - Left.W - 24.f, 740 };
	Panel(Right);
	if (bStorage)
	{
		Txt(TEXT("Lagerhaus"), Right.X + 24.f, Right.Y + 16.f, 24, Paper, 0.f, true);
		if (FFrontierInventory* Store = Player->OpenStorage())
		{
			for (int32 i = 0; i < Store->Slots.Num(); ++i)
			{
				Slot(*Store, i, { Right.X + 24.f + (float)(i % 6) * (SlotW + Gap), Right.Y + 74.f + (float)(i / 6) * (SlotW + Gap), SlotW, SlotW }, false);
			}
		}
	}
	else
	{
		Txt(TEXT("Herstellen"), Right.X + 24.f, Right.Y + 16.f, 24, Paper, 0.f, true);
		Txt(Player->NearWorkbench() ? TEXT("Werkbank in der Nähe: mehr Planken") : TEXT("Ohne Werkbank"), Right.X + Right.W - 24.f, Right.Y + 24.f, 14, Player->NearWorkbench() ? FLinearColor(0.45f, 0.75f, 0.25f) : Muted, 1.f);
		float Y = Right.Y + 74.f;
		for (const FFrontierRecipe& R : DB.Recipes)
		{
			const FRect Row = { Right.X + 24.f, Y, Right.W - 48.f, 98 };
			const bool bUnlocked = Player->Progress.IsUnlocked(R.Id);
			Fill(Row, SlotColor);
			Frame(Row, Line);
			Icon(R.Output, { Row.X + 12.f, Row.Y + 13.f, 72, 72 }, bUnlocked ? 1.f : 0.25f);
			const int32 Out = R.OutputCount + (Player->NearWorkbench() ? R.WorkbenchBonus : 0);
			Txt(DB.NameOf(R.Output) + (Out > 1 ? FString::Printf(TEXT(" x%d"), Out) : FString()), Row.X + 100.f, Row.Y + 12.f, 18, bUnlocked ? Paper : Muted, 0.f, true);
			if (bUnlocked)
			{
				Costs(R.Cost, Row.X + 100.f, Row.Y + 50.f, false);
				if (Button(TEXT("Herstellen"), { Row.X + Row.W - 172.f, Row.Y + 24.f, 156, 50 }, FFrontierDatabase::CanPay(Player->Inventory, R.Cost))) { Player->TryCraft(R.Id); }
			}
			else { Txt(FString::Printf(TEXT("Ab Level %d"), R.UnlockLevel), Row.X + 100.f, Row.Y + 52.f, 15, Muted); }
			Y += 106.f;
		}
	}

	// Ausserhalb der Fenster ablegen = in die Welt werfen
	const bool bOutside = !Left.Has(Mouse) && !Right.Has(Mouse);
	if (DragFrom && !bSlotHandled && (bClicked || (bReleased && FVector2D::Distance(DragStart, Mouse) > 14.0)))
	{
		if (bOutside) { Player->DropSlot(*DragFrom, DragSlot); }
		DragFrom = nullptr;
	}
}

void AFrontierHUD::DrawBuildMenu()
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	Fill({ 0, 0, W, H }, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	const int32 Columns = 5;
	const float TW = 296.f, TH = 224.f, Gap = 14.f;
	const int32 Rows = (DB.Builds.Num() + Columns - 1) / Columns;
	const FRect R = { W * 0.5f - (Columns * (TW + Gap) - Gap) * 0.5f - 28.f, 110, Columns * (TW + Gap) - Gap + 56.f, 84.f + (float)Rows * (TH + Gap) + 14.f };
	Panel(R);
	Txt(TEXT("Bauen"), R.X + 28.f, R.Y + 18.f, 26, Paper, 0.f, true);
	Txt(TEXT("Bauteil wählen, dann im Wald platzieren"), R.X + R.W - 28.f, R.Y + 28.f, 15, Muted, 1.f);
	for (int32 i = 0; i < DB.Builds.Num(); ++i)
	{
		const FFrontierBuildDef& D = DB.Builds[i];
		const FRect T = { R.X + 28.f + (float)(i % Columns) * (TW + Gap), R.Y + 80.f + (float)(i / Columns) * (TH + Gap), TW, TH };
		const bool bUnlocked = Player->Progress.IsUnlocked(D.Id);
		const bool bHover = bUnlocked && T.Has(Mouse);
		Fill(T, bHover ? FLinearColor(0.12f, 0.13f, 0.10f, 0.95f) : SlotColor);
		Frame(T, bHover ? Amber : Line);
		Icon(D.Id, { T.X + TW * 0.5f - 58.f, T.Y + 8.f, 116, 116 }, bUnlocked ? 1.f : 0.22f);
		Txt(D.Name, T.X + 16.f, T.Y + 128.f, 17, bUnlocked ? Paper : Muted, 0.f, true);
		if (!bUnlocked) { Txt(FString::Printf(TEXT("Ab Level %d"), D.UnlockLevel), T.X + 16.f, T.Y + 172.f, 15, Muted); continue; }
		// Vier Materialien passen nur enger nebeneinander.
		float CX = T.X + 14.f;
		const float Step = D.Cost.Num() > 3 ? 68.f : 88.f;
		for (const FFrontierCost& C : D.Cost)
		{
			const bool bHave = Player->Inventory.CountOf(C.Item) >= C.Count;
			Icon(C.Item, { CX, T.Y + 172.f, 32, 32 });
			Txt(FString::Printf(TEXT("%d"), C.Count), CX + 36.f, T.Y + 175.f, 15, bHave ? Paper : Red, 0.f, true);
			CX += Step;
		}
		if (bHover) { Tooltip = D.Name; TooltipInfo = D.Info; }
		if (Click(T)) { Player->PlayUI(FName(TEXT("Click"))); Player->SelectBuild(D.Id); }
	}
}

void AFrontierHUD::DrawPause()
{
	Fill({ 0, 0, W, H }, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	const FRect R = { W * 0.5f - 230.f, 200, 460, 660 };
	Panel(R);
	Txt(TEXT("Pause"), W * 0.5f, R.Y + 24.f, 32, Paper, 0.5f, true);
	float Y = R.Y + 100.f;
	auto Row = [&](const FString& Label) { const FRect B = { R.X + 40.f, Y, R.W - 80.f, 56 }; Y += 68.f; return Button(Label, B); };
	if (Row(TEXT("Weiter"))) { Player->OpenScreen(EFrontierScreen::None); return; }
	if (Row(TEXT("Speichern"))) { Player->SaveNow(true); }
	if (Row(TEXT("Letzten Spielstand laden"))) { Player->ReloadSave(); return; }
	if (Row(TEXT("Steuerung"))) { Player->OpenScreen(EFrontierScreen::Help); return; }
	if (Row(bConfirmNew ? TEXT("Wirklich? Spielstand wird gelöscht") : TEXT("Neues Spiel")))
	{
		if (bConfirmNew) { Player->NewGame(); return; }
		bConfirmNew = true;
	}
	if (Row(TEXT("Speichern und beenden"))) { Player->QuitGame(); return; }
	Y += 14.f;
	Txt(TEXT("Mausempfindlichkeit"), R.X + 40.f, Y + 8.f, 15, Muted);
	if (Button(TEXT("-"), { R.X + R.W - 188.f, Y, 44, 44 })) { Player->MouseSensitivity = FMath::Max(0.2f, Player->MouseSensitivity - 0.2f); }
	Txt(FString::Printf(TEXT("%.1f"), Player->MouseSensitivity), R.X + R.W - 114.f, Y + 7.f, 17, Paper, 0.5f, true);
	if (Button(TEXT("+"), { R.X + R.W - 84.f, Y, 44, 44 })) { Player->MouseSensitivity = FMath::Min(6.f, Player->MouseSensitivity + 0.2f); }
}

void AFrontierHUD::DrawHelp()
{
	Fill({ 0, 0, W, H }, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	const FRect R = { W * 0.5f - 400.f, 130, 800, 820 };
	Panel(R);
	Txt(TEXT("Steuerung"), R.X + 40.f, R.Y + 26.f, 28, Paper, 0.f, true);
	const TCHAR* Lines[][2] = {
		{ TEXT("W A S D"), TEXT("Bewegen") }, { TEXT("Maus"), TEXT("Umsehen") }, { TEXT("Umschalt"), TEXT("Rennen (kostet Ausdauer)") },
		{ TEXT("Leertaste"), TEXT("Springen") }, { TEXT("E"), TEXT("Sammeln, Türen, Lager, Werkbank, Feuer") },
		{ TEXT("Linke Maustaste"), TEXT("Schlagen, Werkzeug benutzen, Bauteil setzen") }, { TEXT("1 bis 8, Mausrad"), TEXT("Schnellleiste") },
		{ TEXT("I"), TEXT("Inventar und Herstellen") }, { TEXT("B"), TEXT("Baumodus") }, { TEXT("R, Mausrad"), TEXT("Bauteil drehen") },
		{ TEXT("Rechte Maustaste"), TEXT("Platzierung abbrechen, Beeren essen") }, { TEXT("X"), TEXT("Bauteil abreißen (Holzhammer in der Hand)") },
		{ TEXT("F5"), TEXT("Schnell speichern") }, { TEXT("ESC oder P"), TEXT("Pausemenü") } };
	float Y = R.Y + 92.f;
	for (const auto& L : Lines)
	{
		Txt(L[0], R.X + 40.f, Y, 17, Amber, 0.f, true);
		Txt(L[1], R.X + 280.f, Y, 17, Paper);
		Y += 44.f;
	}
	if (Button(TEXT("Zurück"), { R.X + 40.f, R.Y + R.H - 80.f, 200, 52 })) { Player->OpenScreen(EFrontierScreen::Pause); }
}
