#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "FD2GameMode.generated.h"

UCLASS()
class FRAMEDRAGON_API AFD2GameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AFD2GameMode();
	virtual void StartPlay() override;
};
