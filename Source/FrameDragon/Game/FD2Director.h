// Owns the FD2 logic host, the runtime graphics and the 2D view (SFD2Overlay).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FD2Host.h"
#include "FD2Assets.h"
#include "FD2Director.generated.h"

class SFD2Overlay;
class SFD2DevMenu;
class UCameraComponent;
class UAudioComponent;
class UFD2StreamWave;
class UTextureRenderTarget2D;
class FWidgetRenderer;
namespace FD2 { class FMusicSynth; class FSfxMixer; }

UCLASS()
class FRAMEDRAGON_API AFD2Director : public AActor
{
	GENERATED_BODY()

public:
	AFD2Director();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	FFD2Host* GetHost() const { return Host.Get(); }
	FFD2Assets* GetAssets() const { return Assets.Get(); }
	SFD2DevMenu* GetDevMenu() const { return DevMenu.Get(); }
	// Map window in the squares of UI.Phase.Mosaic, for the banners between the phases.
	FFD2Sprite Mosaic() const { return { &MosaicBrush, 312.f, 192.f }; }
	// Map scroll position in tiles, eased toward the logic's scroll window.
	FVector2D GetViewScroll() const { return ViewScroll; }
	void RequestScreenshot(const FString& Name);
	// Map zoom (tiles, units and cursor together): starts from -FD2UnitScale= / [FD2] UnitScale; the mouse wheel or +/- steps
	// through 1x / 1.5x / 2x in game and the choice is saved back to [FD2] UnitScale (auto-script "zoom" steps do not save).
	static float MapScale();
	static void StepMapScale(int32 Dir, bool bSave = true);
	static double MapScaleChangedAt();

private:
	void UpdateScroll(float DeltaSeconds);
	void DrawMosaic();
	void InitAudio();
	void PumpAudio();

	UPROPERTY() USceneComponent* Root = nullptr;
	UPROPERTY() UCameraComponent* Camera = nullptr;
	UPROPERTY() UFD2StreamWave* MusicWave = nullptr;
	UPROPERTY() UFD2StreamWave* SfxWave = nullptr;
	UPROPERTY() UAudioComponent* MusicAudio = nullptr;
	UPROPERTY() UAudioComponent* SfxAudio = nullptr;
	UPROPERTY() UTextureRenderTarget2D* MosaicMap = nullptr;   // the map window in original pixels
	UPROPERTY() UTexture2D* MosaicTex = nullptr;
	TArray<FColor> MosaicFrom;
	FSlateBrush MosaicBrush;
	FWidgetRenderer* MosaicRenderer = nullptr;
	int32 MosaicSize = 0;
	TSharedPtr<FD2::FMusicSynth> Music;
	TSharedPtr<FD2::FSfxMixer> SfxMix;

	TUniquePtr<FFD2Host> Host;
	TUniquePtr<FFD2Assets> Assets;
	TSharedPtr<SFD2Overlay> Overlay;
	TSharedPtr<SFD2DevMenu> DevMenu;
	FVector2D ViewScroll = FVector2D::ZeroVector;
	const void* ScrollMap = nullptr;
	FString ShotDir;
};
