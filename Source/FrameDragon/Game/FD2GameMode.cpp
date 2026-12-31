#include "FD2GameMode.h"

#include "FD2Director.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpectatorPawn.h"
#include "Engine/World.h"

AFD2GameMode::AFD2GameMode()
{
	PlayerControllerClass = APlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	SpectatorClass = ASpectatorPawn::StaticClass();
}

void AFD2GameMode::StartPlay()
{
	Super::StartPlay();
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// keep the board clear of whatever the hosting level contains at the origin
	GetWorld()->SpawnActor<AFD2Director>(AFD2Director::StaticClass(), FVector(-5000.f, -5000.f, 1000.f), FRotator::ZeroRotator, P);
}
