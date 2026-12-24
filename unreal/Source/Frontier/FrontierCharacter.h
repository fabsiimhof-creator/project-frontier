#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "FrontierBuilding.h"
#include "FrontierTypes.h"
#include "FrontierWorld.h"
#include "FrontierCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UFrontierAssets;

enum class EFrontierScreen : uint8 { None, Inventory, Storage, BuildMenu, Pause, Help };

struct FFrontierMessage
{
	FString Text;
	FName Icon;
	float Age = 0.f;
	bool bBig = false;
};

/** Spielfigur: Bewegung, Haende, Sammeln, Faellen, Crafting, Baumodus. */
UCLASS()
class FRONTIER_API AFrontierCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AFrontierCharacter();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- vom HUD benutzt
	void OpenScreen(EFrontierScreen NewScreen);
	bool TryCraft(FName RecipeId);
	void UseItem(int32 Slot);
	void DropSlot(FFrontierInventory& From, int32 Slot);
	void SelectBuild(FName BuildId);
	bool SaveNow(bool bMessage);
	void ReloadSave();
	void NewGame();
	void QuitGame();
	void Notify(const FString& Text, FName Icon = NAME_None, bool bBig = false);
	void PlayUI(FName Sound);
	FFrontierInventory* OpenStorage();
	const FFrontierObjective* CurrentObjective() const;
	bool NearWorkbench() const { return bNearWorkbench; }
	AFrontierWorld* GetFrontierWorld() const { return World3D; }

	static constexpr int32 HotbarSlots = 8;
	static constexpr int32 InventorySlots = 32;

	UPROPERTY() FFrontierInventory Inventory;
	UPROPERTY() FFrontierProgress Progress;
	int32 HotbarIndex = 0;
	float Stamina = 100.f;
	float MouseSensitivity = 1.7f;
	EFrontierScreen Screen = EFrontierScreen::None;
	FName PlacingId;
	FFrontierPlacement Placement;
	FString FocusPrompt;
	/** 0..1, kleiner 0 = nichts im Visier. */
	float TargetHealth = -1.f;
	TArray<FFrontierMessage> Messages;

private:
	void HandleKeys();
	void HandleMovement(float DeltaSeconds);
	void UpdateFocus();
	void Interact();
	void StartSwing();
	void SwingImpact();
	void UpdatePlacement();
	void PlacePiece();
	void DismantleFocused();
	void CancelPlacing();
	void UpdateHands(float DeltaSeconds);
	void GainXP(int32 Amount);
	void GiveOrDrop(FName Item, int32 Count);
	bool Pressed(const FKey& Key) const;
	bool Down(const FKey& Key) const;
	const FFrontierItemDef* HeldItem() const;
	void Footstep();

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<USceneComponent> RightPivot;
	UPROPERTY() TObjectPtr<USceneComponent> LeftPivot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RightOpen;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RightGrip;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftHand;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Tool;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ghost;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> GhostLeaf;
	UPROPERTY() TObjectPtr<AFrontierWorld> World3D;
	UPROPERTY() TObjectPtr<UFrontierAssets> Assets;

	FFrontierFocusHit Focus;
	int32 StorageIndex = INDEX_NONE;
	FName ShownTool;
	FName ShownGhost;
	bool bGhostValid = false;
	bool bNearWorkbench = false;
	bool bSkipSave = false;
	float PlacingYaw = 0.f;

	float SwingTime = -1.f;
	float SwingLength = 0.8f;
	bool bSwingHit = false;
	float ReachTime = -1.f;
	float HitShake = 0.f;
	float WalkPhase = 0.f;
	float StepDistance = 0.f;
	float IdleTime = 0.f;
	float AutoSave = 0.f;
	FVector2D Sway = FVector2D::ZeroVector;
};
