#include "FrontierGameMode.h"
#include "FrontierCharacter.h"
#include "FrontierHUD.h"
#include "FrontierSave.h"
#include "FrontierWorld.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

AFrontierGameMode::AFrontierGameMode()
{
	DefaultPawnClass = AFrontierCharacter::StaticClass();
	HUDClass = AFrontierHUD::StaticClass();
}

void AFrontierGameMode::StartPlay()
{
	// Die Welt entsteht vor allen BeginPlay-Aufrufen, damit der Spieler sofort Boden unter den Fuessen hat.
	if (UGameplayStatics::DoesSaveGameExist(UFrontierSave::SlotName(), 0))
	{
		LoadedSave = Cast<UFrontierSave>(UGameplayStatics::LoadGameFromSlot(UFrontierSave::SlotName(), 0));
	}
	World3D = GetWorld()->SpawnActor<AFrontierWorld>(AFrontierWorld::StaticClass(), FTransform::Identity);
	World3D->BuildWorld(LoadedSave);
	Super::StartPlay();
}
