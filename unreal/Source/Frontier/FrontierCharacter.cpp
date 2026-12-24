#include "FrontierCharacter.h"
#include "Frontier.h"
#include "FrontierAssets.h"
#include "FrontierEffects.h"
#include "FrontierGameMode.h"
#include "FrontierModels.h"
#include "FrontierSave.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

AFrontierCharacter::AFrontierCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true; // Menues muessen in der Pause auf Tasten reagieren
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	bUseControllerRotationYaw = true;

	GetCapsuleComponent()->InitCapsuleSize(32.f, 90.f);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 330.f;
	Move->MaxAcceleration = 1500.f;
	Move->BrakingDecelerationWalking = 1400.f;
	Move->GroundFriction = 7.f;
	Move->JumpZVelocity = 430.f;
	Move->AirControl = 0.25f;
	Move->MaxStepHeight = 48.f;
	Move->SetWalkableFloorAngle(50.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0, 0, 74));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(90.f);

	RightPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RightPivot"));
	RightPivot->SetupAttachment(Camera);
	LeftPivot = CreateDefaultSubobject<USceneComponent>(TEXT("LeftPivot"));
	LeftPivot->SetupAttachment(Camera);

	auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent)
	{
		UStaticMeshComponent* M = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		M->SetupAttachment(Parent);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		return M;
	};
	RightOpen = MakeMesh(TEXT("RightOpen"), RightPivot);
	RightGrip = MakeMesh(TEXT("RightGrip"), RightPivot);
	Tool = MakeMesh(TEXT("Tool"), RightPivot);
	LeftHand = MakeMesh(TEXT("LeftHand"), LeftPivot);
	Ghost = MakeMesh(TEXT("Ghost"), GetCapsuleComponent());
	Ghost->SetUsingAbsoluteLocation(true);
	Ghost->SetUsingAbsoluteRotation(true);
	Ghost->SetVisibility(false);
	GhostLeaf = MakeMesh(TEXT("GhostLeaf"), Ghost);
	GhostLeaf->SetVisibility(false);
}

void AFrontierCharacter::BeginPlay()
{
	Super::BeginPlay();
	AFrontierGameMode* Mode = GetWorld()->GetAuthGameMode<AFrontierGameMode>();
	World3D = Mode ? Mode->World3D.Get() : nullptr;
	if (!World3D) { UE_LOG(LogFrontier, Error, TEXT("FrontierGameMode fehlt - bitte in den World Settings setzen.")); return; }
	Assets = World3D->GetAssets();

	RightOpen->SetStaticMesh(Assets->Mesh(FName(TEXT("HandR"))));
	RightGrip->SetStaticMesh(Assets->Mesh(FName(TEXT("GripR"))));
	LeftHand->SetStaticMesh(Assets->Mesh(FName(TEXT("HandL"))));
	// Ursprung des Werkzeugs liegt in der Faust.
	Tool->SetRelativeLocation(FVector(9.6f, -2.7f, 0.f));

	FVector Start(0.f, 0.f, 0.f);
	FRotator View(0.f, 30.f, 0.f);
	if (const UFrontierSave* S = Mode->LoadedSave)
	{
		Inventory = S->Inventory;
		Progress = S->Progress;
		HotbarIndex = FMath::Clamp(S->HotbarIndex, 0, HotbarSlots - 1);
		Stamina = S->Stamina;
		MouseSensitivity = S->MouseSensitivity;
		Start = S->PlayerLocation;
		View = S->PlayerView;
		Notify(TEXT("Spielstand geladen"));
	}
	else
	{
		Start.Z = World3D->Terrain.HeightAt(0.f, 0.f) + 95.f;
		Notify(TEXT("Willkommen in deinem Wald"), NAME_None, true);
	}
	if (Inventory.Slots.Num() < InventorySlots) { Inventory.Slots.SetNum(InventorySlots); }
	TArray<FName> Ignored;
	Progress.RefreshUnlocks(Ignored);

	SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
	if (Controller) { Controller->SetControlRotation(View); }
	OpenScreen(EFrontierScreen::None);
	if (!Assets->bImported) { Notify(TEXT("Texturen fehlen noch: Projekt im Editor öffnen und auf den Import warten")); }
}

void AFrontierCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	if (!bSkipSave) { SaveNow(false); }
	Super::EndPlay(Reason);
}

// ==================================================================== Eingabe

bool AFrontierCharacter::Pressed(const FKey& Key) const
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	return PC && PC->WasInputKeyJustPressed(Key);
}

bool AFrontierCharacter::Down(const FKey& Key) const
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	return PC && PC->IsInputKeyDown(Key);
}

void AFrontierCharacter::OpenScreen(EFrontierScreen NewScreen)
{
	Screen = NewScreen;
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC) { return; }
	const bool bMenu = Screen != EFrontierScreen::None;
	UGameplayStatics::SetGamePaused(this, Screen == EFrontierScreen::Pause || Screen == EFrontierScreen::Help);
	PC->bShowMouseCursor = bMenu;
	if (bMenu)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		FocusPrompt.Reset();
	}
	else { PC->SetInputMode(FInputModeGameOnly()); }
}

void AFrontierCharacter::HandleKeys()
{
	const bool bBack = Pressed(EKeys::Escape) || Pressed(EKeys::P);
	if (Screen != EFrontierScreen::None)
	{
		const bool bClose = bBack
			|| (Pressed(EKeys::I) && (Screen == EFrontierScreen::Inventory || Screen == EFrontierScreen::Storage))
			|| (Pressed(EKeys::E) && Screen == EFrontierScreen::Storage)
			|| (Pressed(EKeys::B) && Screen == EFrontierScreen::BuildMenu);
		if (bClose) { OpenScreen(Screen == EFrontierScreen::Help ? EFrontierScreen::Pause : EFrontierScreen::None); }
		return;
	}

	if (bBack)
	{
		if (!PlacingId.IsNone()) { CancelPlacing(); }
		else { OpenScreen(EFrontierScreen::Pause); }
		return;
	}
	if (Pressed(EKeys::I)) { CancelPlacing(); OpenScreen(EFrontierScreen::Inventory); return; }
	if (Pressed(EKeys::B)) { CancelPlacing(); OpenScreen(EFrontierScreen::BuildMenu); return; }

	const FKey Digits[HotbarSlots] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight };
	for (int32 i = 0; i < HotbarSlots; ++i) { if (Pressed(Digits[i])) { HotbarIndex = i; SwingTime = -1.f; } }

	const int32 Wheel = (Pressed(EKeys::MouseScrollDown) ? 1 : 0) - (Pressed(EKeys::MouseScrollUp) ? 1 : 0);
	if (!PlacingId.IsNone())
	{
		const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(PlacingId);
		const float Step = Def && Def->Snap == EFrontierSnap::Free ? 15.f : 90.f;
		if (Pressed(EKeys::R)) { PlacingYaw = FMath::Fmod(PlacingYaw + 90.f, 360.f); }
		if (Wheel != 0) { PlacingYaw = FMath::Fmod(PlacingYaw + Step * Wheel + 360.f, 360.f); }
		if (Pressed(EKeys::RightMouseButton)) { CancelPlacing(); }
		else if (Pressed(EKeys::LeftMouseButton)) { PlacePiece(); }
	}
	else
	{
		if (Wheel != 0) { HotbarIndex = (HotbarIndex + Wheel + HotbarSlots) % HotbarSlots; SwingTime = -1.f; }
		if (Down(EKeys::LeftMouseButton)) { StartSwing(); }
		if (Pressed(EKeys::X)) { DismantleFocused(); }
	}
	if (Pressed(EKeys::E)) { Interact(); }
	if (Pressed(EKeys::SpaceBar)) { Jump(); }
	if (Pressed(EKeys::F5)) { SaveNow(true); }
}

void AFrontierCharacter::HandleMovement(float DeltaSeconds)
{
	APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC) { return; }

	float MX = 0.f, MY = 0.f;
	PC->GetInputMouseDelta(MX, MY);
	FRotator View = PC->GetControlRotation();
	View.Yaw += MX * MouseSensitivity;
	View.Pitch = FMath::Clamp(FRotator::NormalizeAxis(View.Pitch) + MY * MouseSensitivity, -85.f, 85.f);
	View.Roll = 0.f;
	PC->SetControlRotation(View);
	Sway.X = FMath::FInterpTo(Sway.X, FMath::Clamp(-MX * 0.35f, -4.f, 4.f), DeltaSeconds, 8.f);
	Sway.Y = FMath::FInterpTo(Sway.Y, FMath::Clamp(-MY * 0.35f, -4.f, 4.f), DeltaSeconds, 8.f);

	const float Forward = (Down(EKeys::W) ? 1.f : 0.f) - (Down(EKeys::S) ? 1.f : 0.f);
	const float Right = (Down(EKeys::D) ? 1.f : 0.f) - (Down(EKeys::A) ? 1.f : 0.f);
	const FRotator Flat(0.f, View.Yaw, 0.f);
	const FVector Wish = (Flat.Vector() * Forward + FRotationMatrix(Flat).GetUnitAxis(EAxis::Y) * Right).GetSafeNormal();
	if (!Wish.IsNearlyZero()) { AddMovementInput(Wish, 1.f); }

	const float FeetZ = (float)GetActorLocation().Z - 90.f;
	const float Depth = FMath::Clamp((FFrontierTerrain::WaterZ - FeetZ) / 110.f, 0.f, 1.f);
	const bool bSprint = Down(EKeys::LeftShift) && Forward > 0.f && Stamina > 1.f && Depth < 0.3f;
	Stamina = FMath::Clamp(Stamina + DeltaSeconds * (bSprint ? -11.f : 9.f), 0.f, 100.f);
	GetCharacterMovement()->MaxWalkSpeed = (bSprint ? 580.f : 330.f) * FMath::Lerp(1.f, 0.42f, Depth);

	// Kartenrand und Notfall, falls die Figur je unter das Gelaende geraet.
	FVector At = GetActorLocation();
	const double Limit = FFrontierTerrain::PlayHalf;
	const FVector Clamped(FMath::Clamp(At.X, -Limit, Limit), FMath::Clamp(At.Y, -Limit, Limit), At.Z);
	const float Ground = World3D->Terrain.HeightAt((float)Clamped.X, (float)Clamped.Y);
	if (!At.Equals(Clamped, 0.1) || At.Z < Ground - 60.f)
	{
		FVector Fixed = Clamped;
		Fixed.Z = FMath::Max(Fixed.Z, (double)Ground + 92.0);
		SetActorLocation(Fixed, false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AFrontierCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!World3D) { return; }
	HandleKeys();
	if (UGameplayStatics::IsGamePaused(this)) { return; }

	for (int32 i = Messages.Num() - 1; i >= 0; --i)
	{
		Messages[i].Age += DeltaSeconds;
		if (Messages[i].Age > (Messages[i].bBig ? 5.f : 3.5f)) { Messages.RemoveAt(i); }
	}
	bNearWorkbench = World3D->IsNearWorkbench(GetActorLocation());

	if (Screen == EFrontierScreen::None)
	{
		HandleMovement(DeltaSeconds);
		UpdateFocus();
	}
	UpdatePlacement();

	if (SwingTime >= 0.f)
	{
		SwingTime += DeltaSeconds;
		if (!bSwingHit && SwingTime >= SwingLength * 0.48f) { bSwingHit = true; SwingImpact(); }
		if (SwingTime >= SwingLength) { SwingTime = -1.f; }
	}
	UpdateHands(DeltaSeconds);

	AutoSave += DeltaSeconds;
	if (AutoSave > 90.f) { SaveNow(false); }
}

// ==================================================================== Fokus und Interaktion

const FFrontierItemDef* AFrontierCharacter::HeldItem() const
{
	const FFrontierStack& S = Inventory.Slots[HotbarIndex];
	return S.IsEmpty() ? nullptr : FFrontierDatabase::Get().FindItem(S.Item);
}

void AFrontierCharacter::UpdateFocus()
{
	const FVector Eye = Camera->GetComponentLocation();
	const FVector Dir = Camera->GetForwardVector();
	FocusPrompt.Reset();
	TargetHealth = -1.f;
	Focus = FFrontierFocusHit();
	if (!PlacingId.IsNone()) { return; }

	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	Focus = World3D->FindFocus(Eye, Dir);
	if (Focus.Type == EFrontierFocus::Pickup)
	{
		const FFrontierStack S = World3D->PickupContent(Focus.Index);
		FocusPrompt = FString::Printf(TEXT("[E]  %s sammeln"), *DB.NameOf(S.Item));
	}
	else if (Focus.Type == EFrontierFocus::Drop)
	{
		const FFrontierDrop& D = World3D->Drops[Focus.Index];
		FocusPrompt = FString::Printf(TEXT("[E]  %s x%d aufheben"), *DB.NameOf(D.Item), D.Count);
	}
	else if (Focus.Type == EFrontierFocus::Piece)
	{
		const FFrontierPiece& P = World3D->Pieces[Focus.Index];
		if (const FFrontierBuildDef* Def = DB.FindBuild(P.Id))
		{
			if (Def->StorageSlots > 0) { FocusPrompt = TEXT("[E]  Lager öffnen"); }
			else if (Def->bDoor) { FocusPrompt = P.bOpen ? TEXT("[E]  Schließen") : TEXT("[E]  Öffnen"); }
			else if (Def->bWorkbench) { FocusPrompt = TEXT("[E]  Werkbank benutzen"); }
			else if (Def->bCampfire) { FocusPrompt = TEXT("[E]  Rasten und speichern"); }
			const FFrontierItemDef* Held = HeldItem();
			if (Held && Held->Id == FName(TEXT("WoodHammer")))
			{
				if (!FocusPrompt.IsEmpty()) { FocusPrompt += TEXT("     "); }
				FocusPrompt += FString::Printf(TEXT("[X]  %s abreißen"), *Def->Name);
			}
		}
	}

	if (Focus.Type == EFrontierFocus::None || Focus.Type == EFrontierFocus::Piece)
	{
		const FFrontierChopHit Chop = World3D->FindChop(Eye, Dir, 200.f);
		const FFrontierItemDef* Held = HeldItem();
		if (Chop.bTree)
		{
			TargetHealth = World3D->TreeHealthFraction(Chop.Index);
			if (FocusPrompt.IsEmpty()) { FocusPrompt = Held && Held->TreeDamage > 5.f ? TEXT("[Linke Maustaste]  Baum fällen") : TEXT("Du brauchst ein Beil oder eine Axt"); }
		}
		else if (Chop.bBoulder)
		{
			TargetHealth = World3D->BoulderHealthFraction(Chop.Index);
			if (FocusPrompt.IsEmpty()) { FocusPrompt = Held && Held->RockDamage > 10.f ? TEXT("[Linke Maustaste]  Fels zerlegen") : TEXT("Mit dem Holzhammer zerlegst du Felsen"); }
		}
	}
}

void AFrontierCharacter::GiveOrDrop(FName Item, int32 Count)
{
	const int32 Rest = Inventory.Add(Item, Count);
	if (Rest > 0)
	{
		FVector At = GetActorLocation() + GetActorForwardVector() * 90.0;
		At.Z = FMath::Max((double)World3D->Terrain.HeightAt((float)At.X, (float)At.Y), GetActorLocation().Z - 90.0);
		World3D->AddDrop(Item, Rest, At, (float)GetActorRotation().Yaw);
		Notify(TEXT("Inventar voll, Rest liegt am Boden"));
	}
}

void AFrontierCharacter::Interact()
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	if (Focus.Type == EFrontierFocus::Pickup || Focus.Type == EFrontierFocus::Drop)
	{
		FFrontierStack S;
		if (Focus.Type == EFrontierFocus::Pickup) { S = World3D->PickupContent(Focus.Index); }
		else { S.Item = World3D->Drops[Focus.Index].Item; S.Count = World3D->Drops[Focus.Index].Count; }
		if (!Inventory.CanFit(S.Item, S.Count)) { Notify(TEXT("Dein Inventar ist voll")); PlayUI(FName(TEXT("Error"))); return; }
		if (Focus.Type == EFrontierFocus::Pickup) { World3D->TakePickup(Focus.Index); }
		else { World3D->TakeDrop(Focus.Index); }
		Focus = FFrontierFocusHit(); // Index ist ab jetzt ungueltig
		Inventory.Add(S.Item, S.Count);
		ReachTime = 0.f;
		PlayUI(FName(TEXT("Pickup")));
		Notify(FString::Printf(TEXT("+%d %s"), S.Count, *DB.NameOf(S.Item)), S.Item);
		Progress.Count(FName(*(FString(TEXT("Gather.")) + S.Item.ToString())), S.Count);
		if (const FFrontierItemDef* Def = DB.FindItem(S.Item)) { GainXP(Def->GatherXP * S.Count); }
		return;
	}
	if (Focus.Type != EFrontierFocus::Piece || !World3D->Pieces.IsValidIndex(Focus.Index)) { return; }

	const FFrontierBuildDef* Def = DB.FindBuild(World3D->Pieces[Focus.Index].Id);
	if (!Def) { return; }
	if (Def->StorageSlots > 0) { StorageIndex = Focus.Index; OpenScreen(EFrontierScreen::Storage); PlayUI(FName(TEXT("Door"))); }
	else if (Def->bDoor) { ReachTime = 0.f; World3D->TogglePiece(Focus.Index); }
	else if (Def->bWorkbench) { OpenScreen(EFrontierScreen::Inventory); }
	else if (Def->bCampfire)
	{
		Stamina = 100.f;
		SaveNow(true);
	}
}

FFrontierInventory* AFrontierCharacter::OpenStorage()
{
	return Screen == EFrontierScreen::Storage && World3D && World3D->Pieces.IsValidIndex(StorageIndex) ? &World3D->Pieces[StorageIndex].Storage : nullptr;
}

// ==================================================================== Schlagen

void AFrontierCharacter::StartSwing()
{
	if (SwingTime >= 0.f) { return; }
	const FFrontierItemDef* Held = HeldItem();
	const bool bTool = Held && Held->IsTool();
	SwingLength = (bTool ? Held->SwingTime : 0.55f) * (Stamina < 5.f ? 1.6f : 1.f);
	if (bTool) { Stamina = FMath::Max(0.f, Stamina - 3.5f); }
	SwingTime = 0.f;
	bSwingHit = false;
	PlayUI(FName(TEXT("Swing")));
}

void AFrontierCharacter::SwingImpact()
{
	const FVector Eye = Camera->GetComponentLocation();
	const FVector Dir = Camera->GetForwardVector();
	const FFrontierChopHit Hit = World3D->FindChop(Eye, Dir, 200.f);
	if (!Hit.bTree && !Hit.bBoulder) { return; }

	const FFrontierItemDef* Held = HeldItem();
	const float Damage = Held ? (Hit.bTree ? Held->TreeDamage : Held->RockDamage) : 0.f;
	HitShake = 1.f;
	if (Damage <= 0.f)
	{
		AFrontierWorld::PlayAt(this, Assets, FName(TEXT("Step")), Hit.Point, 0.6f);
		return;
	}
	if (Hit.bTree)
	{
		AFrontierWorld::PlayAt(this, Assets, FName(TEXT("Chop")), Hit.Point, 1.f, FMath::FRandRange(0.92f, 1.08f));
		AFrontierDebris::Burst(GetWorld(), Assets, Hit.Point, Hit.Normal, 13, 240.f, 0.9f, FLinearColor(0.50f, 0.33f, 0.17f));
		AFrontierDebris::Burst(GetWorld(), Assets, Hit.Point, Hit.Normal, 6, 180.f, 1.0f, FLinearColor(0.08f, 0.05f, 0.03f));
		if (World3D->HitTree(Hit.Index, Damage, Dir))
		{
			Progress.Count(FName(TEXT("Fell")));
			Notify(TEXT("Baum fällt!"), FName(TEXT("Wood")));
			GainXP(15);
			AutoSave = FMath::Max(AutoSave, 80.f);
		}
	}
	else
	{
		AFrontierWorld::PlayAt(this, Assets, FName(TEXT("Rock")), Hit.Point, 1.f, FMath::FRandRange(0.92f, 1.08f));
		AFrontierDebris::Burst(GetWorld(), Assets, Hit.Point, Hit.Normal, 12, 260.f, 0.8f, FLinearColor(0.25f, 0.25f, 0.24f));
		if (World3D->HitBoulder(Hit.Index, Damage))
		{
			Notify(TEXT("Fels zerbrochen"), FName(TEXT("Stone")));
			GainXP(12);
		}
	}
}

// ==================================================================== Crafting, XP

bool AFrontierCharacter::TryCraft(FName RecipeId)
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	const FFrontierRecipe* R = DB.FindRecipe(RecipeId);
	if (!R || !Progress.IsUnlocked(RecipeId)) { return false; }
	const int32 Before = Inventory.CountOf(R->Output);
	if (!FFrontierDatabase::Craft(Inventory, *R, bNearWorkbench))
	{
		Notify(FFrontierDatabase::CanPay(Inventory, R->Cost) ? TEXT("Kein Platz im Inventar") : TEXT("Dir fehlt Material"));
		PlayUI(FName(TEXT("Error")));
		return false;
	}
	const int32 Made = Inventory.CountOf(R->Output) - Before;
	PlayUI(FName(TEXT("Craft")));
	Notify(FString::Printf(TEXT("+%d %s hergestellt"), Made, *DB.NameOf(R->Output)), R->Output);
	Progress.Count(FName(*(FString(TEXT("Craft.")) + R->Output.ToString())), Made);
	GainXP(R->XP);

	// Neues Werkzeug direkt in die Schnellleiste legen.
	const FFrontierItemDef* Def = DB.FindItem(R->Output);
	if (Def && Def->IsTool())
	{
		for (int32 i = HotbarSlots; i < Inventory.Slots.Num(); ++i)
		{
			if (Inventory.Slots[i].IsEmpty() || Inventory.Slots[i].Item != R->Output) { continue; }
			for (int32 h = 0; h < HotbarSlots; ++h)
			{
				const FFrontierItemDef* There = Inventory.Slots[h].IsEmpty() ? nullptr : DB.FindItem(Inventory.Slots[h].Item);
				if (!There || !There->IsTool()) { FFrontierInventory::MoveSlot(Inventory, i, Inventory, h); break; }
			}
			break;
		}
		for (int32 h = 0; h < HotbarSlots; ++h) { if (!Inventory.Slots[h].IsEmpty() && Inventory.Slots[h].Item == R->Output) { HotbarIndex = h; } }
	}
	return true;
}

void AFrontierCharacter::GainXP(int32 Amount)
{
	TArray<FName> New;
	const int32 Gained = Progress.AddXP(Amount, New);
	if (Gained <= 0) { return; }
	PlayUI(FName(TEXT("LevelUp")));
	Notify(FString::Printf(TEXT("Level %d erreicht"), Progress.Level), NAME_None, true);
	for (const FName& Id : New)
	{
		const FFrontierRecipe* R = FFrontierDatabase::Get().FindRecipe(Id);
		Notify(FString::Printf(TEXT("%s freigeschaltet: %s"), R ? TEXT("Rezept") : TEXT("Bauteil"), *FFrontierDatabase::Get().NameOf(Id)), R ? R->Output : Id);
	}
}

void AFrontierCharacter::UseItem(int32 Slot)
{
	if (!Inventory.Slots.IsValidIndex(Slot) || Inventory.Slots[Slot].IsEmpty()) { return; }
	const FName Item = Inventory.Slots[Slot].Item;
	const float Energy = Item == FName(TEXT("Berry")) ? 25.f : (Item == FName(TEXT("Mushroom")) ? 15.f : 0.f);
	if (Energy <= 0.f) { return; }
	if (Stamina >= 99.f) { Notify(TEXT("Deine Ausdauer ist voll")); return; }
	Stamina = FMath::Min(100.f, Stamina + Energy);
	if (--Inventory.Slots[Slot].Count <= 0) { Inventory.Slots[Slot] = FFrontierStack(); }
	PlayUI(FName(TEXT("Eat")));
}

void AFrontierCharacter::DropSlot(FFrontierInventory& From, int32 Slot)
{
	if (!From.Slots.IsValidIndex(Slot) || From.Slots[Slot].IsEmpty()) { return; }
	const FFrontierStack S = From.Slots[Slot];
	From.Slots[Slot] = FFrontierStack();
	FVector At = GetActorLocation() + GetActorForwardVector() * 110.0;
	At.Z = FMath::Max((double)World3D->Terrain.HeightAt((float)At.X, (float)At.Y), GetActorLocation().Z - 90.0);
	World3D->AddDrop(S.Item, S.Count, At, (float)GetActorRotation().Yaw);
	PlayUI(FName(TEXT("Pickup")));
}

const FFrontierObjective* AFrontierCharacter::CurrentObjective() const
{
	for (const FFrontierObjective& O : FFrontierDatabase::Get().Objectives)
	{
		if (Progress.GetCount(O.Counter) < O.Needed) { return &O; }
	}
	return nullptr;
}

// ==================================================================== Baumodus

void AFrontierCharacter::SelectBuild(FName BuildId)
{
	if (!Progress.IsUnlocked(BuildId)) { return; }
	PlacingId = BuildId;
	// Vorderseite zeigt zum Spieler.
	PlacingYaw = FMath::GridSnap((float)GetControlRotation().Yaw - 90.f, 15.f) + 360.f;
	OpenScreen(EFrontierScreen::None);
}

void AFrontierCharacter::CancelPlacing()
{
	PlacingId = NAME_None;
	UpdatePlacement();
}

void AFrontierCharacter::UpdatePlacement()
{
	const bool bActive = !PlacingId.IsNone() && Screen == EFrontierScreen::None;
	const FFrontierBuildDef* Def = bActive ? FFrontierDatabase::Get().FindBuild(PlacingId) : nullptr;
	if (!Def)
	{
		Ghost->SetVisibility(false);
		GhostLeaf->SetVisibility(false);
		return;
	}

	FFrontierPlaceQuery Q;
	Q.RayStart = Camera->GetComponentLocation();
	Q.RayDir = Camera->GetForwardVector();
	Q.AimPoint = World3D->AimPoint(Q.RayStart, Q.RayDir, Def->Half.X > 160 ? 1000.f : 750.f, this);
	Q.UserYaw = PlacingYaw;
	Q.PlayerFeet = GetActorLocation() - FVector(0, 0, 90);
	const AFrontierWorld* W = World3D;
	Placement = FFrontierBuildRules::Compute(*Def, Q, World3D->Pieces, World3D->Terrain,
		[W](const FFrontierBuildDef& D, const FVector& Loc, float Yaw) { return W->IsTreeInFootprint(D, Loc, Yaw); });

	const bool bValid = Placement.Error == EFrontierPlaceError::None && FFrontierDatabase::CanPay(Inventory, Def->Cost);
	if (ShownGhost != PlacingId || bGhostValid != bValid)
	{
		ShownGhost = PlacingId;
		bGhostValid = bValid;
		UMaterialInterface* Mat = Assets->Material(bValid ? EFrontierMat::GhostOk : EFrontierMat::GhostBad);
		Ghost->SetStaticMesh(Assets->Mesh(PlacingId));
		for (int32 i = 0; i < Ghost->GetNumMaterials(); ++i) { Ghost->SetMaterial(i, Mat); }
		GhostLeaf->SetStaticMesh(Def->bDoor ? Assets->Mesh(FName(*(PlacingId.ToString() + TEXT(".Leaf")))) : nullptr);
		GhostLeaf->SetRelativeLocation(Def->Hinge);
		for (int32 i = 0; i < GhostLeaf->GetNumMaterials(); ++i) { GhostLeaf->SetMaterial(i, Mat); }
	}
	Ghost->SetWorldLocationAndRotation(Placement.Location, FRotator(0.f, Placement.Yaw, 0.f));
	Ghost->SetVisibility(true);
	GhostLeaf->SetVisibility(Def->bDoor);
}

void AFrontierCharacter::PlacePiece()
{
	const FFrontierDatabase& DB = FFrontierDatabase::Get();
	const FFrontierBuildDef* Def = DB.FindBuild(PlacingId);
	if (!Def) { return; }
	UpdatePlacement();
	if (Placement.Error != EFrontierPlaceError::None)
	{
		Notify(FFrontierBuildRules::ErrorText(Placement.Error));
		PlayUI(FName(TEXT("Error")));
		return;
	}
	if (!FFrontierDatabase::Pay(Inventory, Def->Cost))
	{
		Notify(TEXT("Dir fehlt Material"));
		PlayUI(FName(TEXT("Error")));
		return;
	}
	const FFrontierItemDef* Held = HeldItem();
	const bool bHammer = Held && Held->Id == FName(TEXT("WoodHammer"));
	const float Size = Def->Half.X > 160 ? 2.f : 1.f;

	FFrontierPiece P;
	P.Id = Def->Id;
	P.Location = Placement.Location;
	P.Yaw = Placement.Yaw;
	World3D->AddPiece(P, Size * (bHammer ? 0.7f : 1.3f));
	Progress.Count(FName(*(FString(TEXT("Build.")) + Def->Id.ToString())));
	SwingLength = 0.6f;
	SwingTime = 0.f;
	bSwingHit = true; // nur Animation, kein Treffer
	GainXP(Def->XP);
	AutoSave = FMath::Max(AutoSave, 80.f);
	// Aufstellbare Einzelstuecke beenden den Baumodus, Raster-Teile bleiben gewaehlt.
	if (Def->Snap == EFrontierSnap::Free && !FFrontierDatabase::CanPay(Inventory, Def->Cost)) { CancelPlacing(); }
}

void AFrontierCharacter::DismantleFocused()
{
	const FFrontierItemDef* Held = HeldItem();
	if (Focus.Type != EFrontierFocus::Piece || !World3D->Pieces.IsValidIndex(Focus.Index)) { return; }
	if (!Held || Held->Id != FName(TEXT("WoodHammer"))) { Notify(TEXT("Zum Abreißen brauchst du den Holzhammer")); return; }
	const FFrontierPiece P = World3D->Pieces[Focus.Index];
	const FFrontierBuildDef* Def = FFrontierDatabase::Get().FindBuild(P.Id);
	if (!Def) { return; }
	for (const FFrontierStack& S : P.Storage.Slots)
	{
		if (!S.IsEmpty()) { Notify(TEXT("Räume zuerst das Lager leer")); PlayUI(FName(TEXT("Error"))); return; }
	}
	if (FFrontierBuildRules::CarriesSomething(Focus.Index, World3D->Pieces))
	{
		Notify(TEXT("Reiße zuerst ab, was darauf steht"));
		PlayUI(FName(TEXT("Error")));
		return;
	}
	const FVector Mid = P.Location + FRotator(0.f, P.Yaw, 0.f).RotateVector(Def->Center);
	World3D->RemovePiece(Focus.Index);
	Focus = FFrontierFocusHit();
	AFrontierWorld::PlayAt(this, Assets, FName(TEXT("Dismantle")), Mid);
	AFrontierDebris::Burst(GetWorld(), Assets, Mid, FVector::UpVector, 26, 300.f, 1.6f, FLinearColor(0.35f, 0.22f, 0.12f));
	for (const FFrontierCost& C : Def->Cost)
	{
		// Bausaetze (Lagerplatz, Werkbank) kommen ganz zurueck, Baumaterial zur Haelfte.
		const int32 Back = C.Count == 1 && Def->Cost.Num() == 1 ? 1 : C.Count / 2;
		if (Back > 0) { GiveOrDrop(C.Item, Back); Notify(FString::Printf(TEXT("+%d %s zurück"), Back, *FFrontierDatabase::Get().NameOf(C.Item)), C.Item); }
	}
}

// ==================================================================== Haende

void AFrontierCharacter::Footstep()
{
	const FVector Feet = GetActorLocation() - FVector(0, 0, 88);
	const float Ground = World3D->Terrain.HeightAt((float)Feet.X, (float)Feet.Y);
	FName Sound(TEXT("Step"));
	if (Feet.Z < FFrontierTerrain::WaterZ) { Sound = FName(TEXT("Splash")); }
	else if (Feet.Z > Ground + 14.f) { Sound = FName(TEXT("WoodStep")); }
	AFrontierWorld::PlayAt(this, Assets, Sound, Feet, 0.45f, FMath::FRandRange(0.9f, 1.1f));
}

void AFrontierCharacter::UpdateHands(float DeltaSeconds)
{
	const FFrontierItemDef* Held = HeldItem();
	const bool bTool = Held && Held->IsTool();
	const FName WantTool = bTool ? Held->Id : FName();
	if (WantTool != ShownTool)
	{
		ShownTool = WantTool;
		Tool->SetStaticMesh(bTool ? Assets->Mesh(WantTool) : nullptr);
	}
	RightGrip->SetVisibility(bTool);
	Tool->SetVisibility(bTool);
	RightOpen->SetVisibility(!bTool);

	// Schrittrhythmus: steuert Wippen und Schrittgeraeusche.
	const bool bGround = GetCharacterMovement()->IsMovingOnGround();
	const float Speed = (float)GetVelocity().Size2D();
	const float Walk = bGround ? FMath::Clamp(Speed / 330.f, 0.f, 1.6f) : 0.f;
	IdleTime += DeltaSeconds;
	WalkPhase += DeltaSeconds * Speed / 330.f * 8.2f;
	if (bGround) { StepDistance += Speed * DeltaSeconds; }
	if (StepDistance > (Speed > 400.f ? 185.f : 140.f)) { StepDistance = 0.f; Footstep(); }

	const float BobY = FMath::Sin(WalkPhase * 0.5f) * 0.9f * Walk;
	const float BobZ = -FMath::Abs(FMath::Cos(WalkPhase * 0.5f)) * 1.3f * Walk + FMath::Sin(IdleTime * 1.6f) * 0.25f;
	HitShake = FMath::FInterpTo(HitShake, 0.f, DeltaSeconds, 11.f);
	Camera->SetRelativeLocation(FVector(0, 0, 74.f + FMath::Sin(WalkPhase) * 1.5f * Walk));

	// ---- Schlag: ausholen, durchziehen, zurueckfuehren.
	FVector RightLoc = bTool ? FVector(33.f, 17.f, -19.f) : FVector(34.f, 19.f, -24.f);
	FRotator RightRot = bTool ? FRotator(-4.f, -9.f, 8.f) : FRotator(16.f, -14.f, 10.f);
	if (SwingTime >= 0.f)
	{
		struct FKeyPose { float T; FVector Loc; FRotator Rot; };
		static const FKeyPose ToolKeys[] = {
			{ 0.00f, FVector(0, 0, 0), FRotator(0, 0, 0) },
			{ 0.30f, FVector(-7, 9, 13), FRotator(48, 14, 22) },
			{ 0.48f, FVector(13, -9, 1), FRotator(-52, -20, -30) },
			{ 0.58f, FVector(11, -8, 0), FRotator(-47, -18, -27) },
			{ 1.00f, FVector(0, 0, 0), FRotator(0, 0, 0) } };
		static const FKeyPose HandKeys[] = {
			{ 0.00f, FVector(0, 0, 0), FRotator(0, 0, 0) },
			{ 0.25f, FVector(-9, 3, 2), FRotator(4, 6, 0) },
			{ 0.48f, FVector(20, -9, 8), FRotator(-6, -12, -14) },
			{ 1.00f, FVector(0, 0, 0), FRotator(0, 0, 0) } };
		const FKeyPose* Keys = bTool ? ToolKeys : HandKeys;
		const int32 Num = bTool ? 5 : 4;
		const float T = FMath::Clamp(SwingTime / SwingLength, 0.f, 1.f);
		for (int32 i = 0; i + 1 < Num; ++i)
		{
			if (T > Keys[i + 1].T) { continue; }
			float A = (T - Keys[i].T) / (Keys[i + 1].T - Keys[i].T);
			A = i == 1 ? A * A : A * A * (3.f - 2.f * A); // Durchzug beschleunigt
			RightLoc += FMath::Lerp(Keys[i].Loc, Keys[i + 1].Loc, A);
			RightRot += (Keys[i].Rot * (1.f - A) + Keys[i + 1].Rot * A);
			break;
		}
	}
	RightLoc += FVector(-HitShake * 2.f, Sway.X * 0.35f + BobY, Sway.Y * 0.35f + BobZ);
	RightRot += FRotator(Sway.Y * 0.8f + HitShake * 5.f, Sway.X * 0.8f, Sway.X * 1.2f);
	RightPivot->SetRelativeLocationAndRotation(RightLoc, RightRot);

	// ---- Linke Hand: greift beim Sammeln nach vorn unten.
	FVector LeftLoc(34.f, -19.f, -25.f + (bTool ? -5.f : 0.f));
	FRotator LeftRot(16.f, 14.f, -10.f);
	if (ReachTime >= 0.f)
	{
		ReachTime += DeltaSeconds;
		const float T = FMath::Clamp(ReachTime / 0.45f, 0.f, 1.f);
		const float A = FMath::Sin(T * PI);
		LeftLoc += FVector(20.f, 12.f, 7.f) * A;
		LeftRot += FRotator(-22.f, 6.f, 34.f) * A;
		if (T >= 1.f) { ReachTime = -1.f; }
	}
	LeftLoc += FVector(0.f, Sway.X * 0.35f + BobY, Sway.Y * 0.35f - FMath::Abs(FMath::Sin(WalkPhase * 0.5f)) * 1.3f * Walk);
	LeftPivot->SetRelativeLocationAndRotation(LeftLoc, LeftRot);
}

// ==================================================================== Meldungen und Spielstand

void AFrontierCharacter::Notify(const FString& Text, FName Icon, bool bBig)
{
	FFrontierMessage M;
	M.Text = Text;
	M.Icon = Icon;
	M.bBig = bBig;
	if (Messages.Num() > 7) { Messages.RemoveAt(0); }
	Messages.Add(M);
}

void AFrontierCharacter::PlayUI(FName Sound)
{
	USoundBase* S = Assets ? Assets->Sound(Sound) : nullptr;
	if (S) { UGameplayStatics::PlaySound2D(this, S, 0.7f); }
}

bool AFrontierCharacter::SaveNow(bool bMessage)
{
	AutoSave = 0.f;
	if (!World3D) { return false; }
	UFrontierSave* S = NewObject<UFrontierSave>();
	World3D->WriteSave(S);
	S->PlayerLocation = GetActorLocation();
	S->PlayerView = Controller ? Controller->GetControlRotation() : GetActorRotation();
	S->Stamina = Stamina;
	S->HotbarIndex = HotbarIndex;
	S->MouseSensitivity = MouseSensitivity;
	S->Inventory = Inventory;
	S->Progress = Progress;
	const bool bOk = UGameplayStatics::SaveGameToSlot(S, UFrontierSave::SlotName(), 0);
	if (!bOk) { Notify(TEXT("Speichern fehlgeschlagen")); }
	else if (bMessage) { Notify(TEXT("Spiel gespeichert")); }
	return bOk;
}

static void RestartLevel(const UObject* Context)
{
	const UWorld* W = Context->GetWorld();
	UGameplayStatics::OpenLevel(Context, FName(*UWorld::RemovePIEPrefix(W->GetOutermost()->GetName())));
}

void AFrontierCharacter::ReloadSave()
{
	if (!UGameplayStatics::DoesSaveGameExist(UFrontierSave::SlotName(), 0)) { Notify(TEXT("Kein Spielstand vorhanden")); return; }
	bSkipSave = true;
	RestartLevel(this);
}

void AFrontierCharacter::NewGame()
{
	bSkipSave = true;
	UGameplayStatics::DeleteGameInSlot(UFrontierSave::SlotName(), 0);
	RestartLevel(this);
}

void AFrontierCharacter::QuitGame()
{
	SaveNow(false);
	UKismetSystemLibrary::QuitGame(this, Cast<APlayerController>(Controller), EQuitPreference::Quit, false);
}
