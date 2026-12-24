#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FrontierTypes.h"
#include "FrontierHUD.generated.h"

class AFrontierCharacter;
class UFrontierAssets;
struct FFrontierCost;

/** Komplette Oberflaeche. Gezeichnet in virtuellen 1080 Zeilen und passend skaliert. */
UCLASS()
class FRONTIER_API AFrontierHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	struct FRect { float X = 0, Y = 0, W = 0, H = 0; bool Has(const FVector2D& P) const { return P.X >= X && P.Y >= Y && P.X < X + W && P.Y < Y + H; } };

	void DrawPlay();
	void DrawInventory(bool bStorage);
	void DrawBuildMenu();
	void DrawPause();
	void DrawHelp();
	void DrawMessages();

	void Fill(const FRect& R, const FLinearColor& Color);
	void Frame(const FRect& R, const FLinearColor& Color, float T = 2.f);
	void Panel(const FRect& R);
	void Txt(const FString& S, float X, float Y, int32 Size, const FLinearColor& Color, float Align = 0.f, bool bBold = false);
	float TxtWidth(const FString& S, int32 Size, bool bBold) const;
	void Icon(FName Id, const FRect& R, float Alpha = 1.f);
	bool Button(const FString& Label, const FRect& R, bool bEnabled = true);
	void Slot(FFrontierInventory& Inv, int32 Index, const FRect& R, bool bSelected);
	void Costs(const TArray<FFrontierCost>& Cost, float X, float Y, bool bRightAlign);
	bool Click(const FRect& R) const { return bClicked && R.Has(Mouse); }

	UPROPERTY() TObjectPtr<AFrontierCharacter> Player;
	UPROPERTY() TObjectPtr<UFrontierAssets> Assets;

	float S = 1.f;             // Skalierung
	float W = 1920.f;          // virtuelle Breite
	static constexpr float H = 1080.f;
	FVector2D Mouse = FVector2D::ZeroVector;
	bool bClicked = false;
	bool bReleased = false;
	bool bRightClicked = false;
	bool bConfirmNew = false;

	// Verschieben: Druecken und ziehen ODER anklicken und Ziel anklicken.
	FFrontierInventory* DragFrom = nullptr;
	int32 DragSlot = INDEX_NONE;
	FVector2D DragStart = FVector2D::ZeroVector;
	bool bSlotHandled = false;
	FString Tooltip;
	FString TooltipInfo;
};
