#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FrontierGameMode.generated.h"

class AFrontierWorld;
class UFrontierSave;

UCLASS()
class FRONTIER_API AFrontierGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFrontierGameMode();
	virtual void StartPlay() override;

	UPROPERTY() TObjectPtr<AFrontierWorld> World3D;
	/** Beim Start geladener Spielstand, nullptr bei neuem Spiel. */
	UPROPERTY() TObjectPtr<UFrontierSave> LoadedSave;
};
