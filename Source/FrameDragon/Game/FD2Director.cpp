#include "FD2Director.h"

#include "FD2Host.h"
#include "FD2Overlay.h"
#include "FD2DevMenu.h"
#include "FD2Audio.h"
#include "Components/AudioComponent.h"
#include "Misc/FileHelper.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWeakWidget.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "HAL/PlatformMisc.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Slate/WidgetRenderer.h"

using namespace FD2;

namespace
{
	float GMapScale = -1.f;
	double GMapScaleChanged = -100.0;
	const float ZoomSteps[] = { 1.f, 1.5f, 2.f };
}

float AFD2Director::MapScale()
{
	if (GMapScale < 0.f)
	{
		float V = 2.f;
		if (!FParse::Value(FCommandLine::Get(), TEXT("FD2UnitScale="), V) && GConfig) GConfig->GetFloat(TEXT("FD2"), TEXT("UnitScale"), V, GGameIni);
		GMapScale = FMath::Clamp(V, 1.f, 3.f);
	}
	return GMapScale;
}

double AFD2Director::MapScaleChangedAt()
{
	return GMapScaleChanged;
}

void AFD2Director::StepMapScale(int32 Dir, bool bSave)
{
	// next zoom step above / below the current scale (an ini value between the steps, e.g. 1.25, moves to its neighbour)
	const float Cur = MapScale();
	float Next = Cur;
	if (Dir > 0) { for (float S : ZoomSteps) if (S > Cur + 0.01f) { Next = S; break; } }
	else { for (int32 I = UE_ARRAY_COUNT(ZoomSteps) - 1; I >= 0; --I) if (ZoomSteps[I] < Cur - 0.01f) { Next = ZoomSteps[I]; break; } }
	GMapScaleChanged = FPlatformTime::Seconds();
	if (Next == Cur) return;
	GMapScale = Next;
	if (bSave && GConfig)
	{
		GConfig->SetFloat(TEXT("FD2"), TEXT("UnitScale"), Next, GGameIni);
		GConfig->Flush(false, GGameIni);
	}
}

AFD2Director::AFD2Director()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
}

void AFD2Director::BeginPlay()
{
	Super::BeginPlay();
	if (GEngine) GEngine->Exec(GetWorld(), TEXT("DisableAllScreenMessages"));
	if (GEngine) GEngine->SetMaxFPS(120.f);   // without it ~1600 pictures a second keep the graphics card busy; here, because GameUserSettings overwrites t.MaxFPS of the ini
	ShotDir = FPaths::ProjectSavedDir() / TEXT("FD2Shots");
	FParse::Value(FCommandLine::Get(), TEXT("FD2Shots="), ShotDir);
	Host = MakeUnique<FFD2Host>();
	Host->OnScreenshot = [this](const FString& Name) { RequestScreenshot(Name); };
	Host->OnQuitRequested = [this]() { FPlatformMisc::RequestExit(false); };
	Host->OnZoomStep = [](int32 Dir) { StepMapScale(Dir, false); };
	Host->OnPress = [this](const FString& Name)
	{
		FSlateApplication& App = FSlateApplication::Get();
		const FKey Key(*Name);
		const FKeyEvent Press(Key, FModifierKeysState(), 0, false, 0, 0);
		const FVector2f At(Overlay->GetTickSpaceGeometry().GetAbsolutePositionAtCoordinates(FVector2f(0.5f, 0.5f)));
		const FPointerEvent Click(0, FSlateApplication::CursorPointerIndex, At, At, { Key }, Key, 0, FModifierKeysState());
		if (Key.IsMouseButton()) { App.ProcessMouseButtonDownEvent(nullptr, Click); App.ProcessMouseButtonUpEvent(Click); }
		else { App.ProcessKeyDownEvent(Press); App.ProcessKeyUpEvent(Press); }
	};
	FString Err;
	Host->Start(Err);

	// graphics come from the user's game directory; FD2Data/gfx holds optional replacements
	Assets = MakeUnique<FFD2Assets>();
	// (-FD2OriginalGfx leaves them out, to compare with the original pictures)
	Assets->Init(Host->Data().Dir(), FParse::Param(FCommandLine::Get(), TEXT("FD2OriginalGfx")) ? FString() : FPaths::ProjectDir() / TEXT("FD2Data/gfx"));
	InitAudio();

	Overlay = SNew(SFD2Overlay).Director(this);
	if (GEngine && GEngine->GameViewport)
	{
		// everything is drawn by the 2D view; the 3D world stays empty
		GEngine->GameViewport->bDisableWorldRendering = true;
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(Overlay.ToSharedRef()), 10);
		DevMenu = SNew(SFD2DevMenu).Director(this);
		GEngine->GameViewport->AddViewportWidgetContent(SNew(SWeakWidget).PossiblyNullContent(DevMenu.ToSharedRef()), 20);
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetViewTarget(this);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Overlay);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(Mode);
		PC->bShowMouseCursor = true;
	}
	FSlateApplication::Get().SetKeyboardFocus(Overlay);
}

void AFD2Director::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Host) Host->Shutdown();
	if (MosaicRenderer) BeginCleanup(MosaicRenderer);
	MosaicRenderer = nullptr;
	if (MusicAudio) MusicAudio->Stop();
	if (SfxAudio) SfxAudio->Stop();
	if (MusicWave) MusicWave->Render = nullptr;
	if (SfxWave) SfxWave->Render = nullptr;
	if (Overlay.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveAllViewportWidgets();
	}
	Overlay.Reset();
	DevMenu.Reset();
	Host.Reset();
	Assets.Reset();
	Super::EndPlay(Reason);
}

void AFD2Director::RequestScreenshot(const FString& Name)
{
	const FString Path = ShotDir / (Name + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
}

	void AFD2Director::UpdateScroll(float DeltaSeconds)
	{
		FGame* G = Host ? Host->Game() : nullptr;
		if (!G) return;
		const float Scale = MapScale();
		const float VisW = 312.f / (24.f * Scale), VisH = 192.f / (24.f * Scale);
		const FVector2D Walk = FVector2D(G->WalkX, G->WalkY) / 24.0;
		FVector2D Target = FVector2D(G->ScrollX, G->ScrollY) + (G->bWalkScroll ? Walk : FVector2D::ZeroVector);
		if (Scale > 1.f && G->MapW > 0 && G->MapH > 0)
		{
			// When tiles, units and cursor are scaled up together (e.g. 2.0x -> 6.5x4 visible tiles), keep the cursor inside the visible window.
			Target.X = FMath::Clamp<float>((float)(G->CurX + Walk.X) - (VisW - 1.f) * 0.5f, 0.f, FMath::Max(0.f, (float)G->MapW - VisW));
			Target.Y = FMath::Clamp<float>((float)(G->CurY + Walk.Y) - (VisH - 1.f) * 0.5f, 0.f, FMath::Max(0.f, (float)G->MapH - VisH));
		}
		// a new map snaps; otherwise glide toward the scroll window
		const void* MapKey = G->Map.GetData();
		if (MapKey != ScrollMap || FVector2D::Distance(ViewScroll, Target) > 8.0 || Host->IsReplay())
		{
			ScrollMap = MapKey;
			ViewScroll = Target;
			return;
		}
		// as fast as the original jumps from tile to tile (30 ms at the original speed), so the view is never behind the game
		ViewScroll = FMath::Vector2DInterpConstantTo(ViewScroll, Target, DeltaSeconds, 34.f * FFD2Host::BaseSpeed);
	}

void AFD2Director::DrawMosaic()
{
	constexpr int32 W = 312, H = 192;
	const int32 N = Host->Game() ? Host->Game()->UI.Phase.Mosaic : 0;
	if (N == MosaicSize) return;
	MosaicSize = N;
	if (N == 0) { MosaicFrom.Reset(); return; }
	if (!MosaicTex)
	{
		MosaicMap = NewObject<UTextureRenderTarget2D>(this);
		MosaicMap->InitCustomFormat(W, H, PF_B8G8R8A8, true);
		MosaicRenderer = new FWidgetRenderer(true);
		MosaicTex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		MosaicTex->Filter = TF_Nearest;
		MosaicTex->UpdateResource();
		MosaicBrush.SetResourceObject(MosaicTex);
	}
	if (MosaicFrom.Num() == 0)
	{
		MosaicRenderer->DrawWidget(MosaicMap, SNew(SFD2Overlay).Director(this).MapPx(1.f), FVector2D(W, H), 0.f);
		MosaicMap->GameThread_GetRenderTargetResource()->ReadPixels(MosaicFrom);
	}
	const int32 Dark = (N - 1) * 255 / 63;
	TSet<uint32> Bright;   // colours 0 .. 15 of the original pictures stay as they are
	const FColor* Pal = Assets->Palette(0);
	for (int32 I = 0; I < 256 && !Assets->HasArt(); ++I) I < 16 ? (void)Bright.Add(Pal[I].DWColor() | 0xff000000) : (void)Bright.Remove(Pal[I].DWColor() | 0xff000000);
	TArray<FColor>* Px = new TArray<FColor>(MosaicFrom);
	for (int32 I = 0; I < Px->Num(); ++I)
	{
		const FColor C = MosaicFrom[I / W / N * N * W + I % W / N * N];
		if (Bright.Contains(C.DWColor() | 0xff000000)) { (*Px)[I] = FColor(C.R, C.G, C.B); continue; }
		(*Px)[I] = FColor(FMath::Max(0, C.R - Dark), FMath::Max(0, C.G - Dark), FMath::Max(0, C.B - Dark));
	}
	MosaicTex->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0, 0, 0, 0, W, H), W * sizeof(FColor), sizeof(FColor), (uint8*)Px->GetData(),
		[Px](uint8*, const FUpdateTextureRegion2D* Region) { delete Px; delete Region; });
}

void AFD2Director::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Host) return;
	if (Overlay.IsValid() && !Overlay->HasKeyboardFocus() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetKeyboardFocus(Overlay);
	}
	Host->SetFastForward((FSlateApplication::IsInitialized() && FSlateApplication::Get().GetModifierKeys().IsShiftDown())
		|| (Overlay.IsValid() && Overlay->IsPadFastForward()));
	Host->Tick(DeltaSeconds);
	PumpAudio();
	UpdateScroll(DeltaSeconds);
	DrawMosaic();
}

void AFD2Director::InitAudio()
{
	// music = FDMUS.DAT through an emulated OPL3 with the game's SAMPLE.OPL timbres; sfx = FDOTHER sample banks
	const int32 Rate = 49716;      // the chip's own
	const FString Dir = Host->Data().Dir();
	TArray<uint8> Lib;
	if (!FFileHelper::LoadFileToArray(Lib, *(Dir / TEXT("SAMPLE.OPL")))) FFileHelper::LoadFileToArray(Lib, *(Dir / TEXT("SAMPLE.AD")));
	Music = MakeShared<FD2::FMusicSynth>(Rate, Lib);
	SfxMix = MakeShared<FD2::FSfxMixer>();

	MusicWave = NewObject<UFD2StreamWave>(this);
	MusicWave->Setup(Rate);
	TSharedPtr<FD2::FMusicSynth> M = Music;
	MusicWave->Render = [M](int16* Out, int32 Frames) { M->Render(Out, Frames); };
	SfxWave = NewObject<UFD2StreamWave>(this);
	SfxWave->Setup(FD2::FSfxMixer::Rate);
	TSharedPtr<FD2::FSfxMixer> S = SfxMix;
	SfxWave->Render = [S](int16* Out, int32 Frames) { S->Render(Out, Frames); };

	// -FD2AudioDump=<seconds>: render every FDMUS song and the system sound bank to Saved/FD2Audio/*.wav (testing)
	int32 DumpSeconds = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("FD2AudioDump="), DumpSeconds) && DumpSeconds > 0)
	{
		auto SaveWav = [](const FString& Path, const TArray<int16>& Pcm, int32 SampleRate, int32 Channels)
		{
			TArray<uint8> W;
			auto U32 = [&](uint32 V) { W.Append(reinterpret_cast<const uint8*>(&V), 4); };
			auto U16 = [&](uint16 V) { W.Append(reinterpret_cast<const uint8*>(&V), 2); };
			const uint32 Bytes = Pcm.Num() * 2;
			W.Append((const uint8*)"RIFF", 4); U32(36 + Bytes); W.Append((const uint8*)"WAVEfmt ", 8);
			U32(16); U16(1); U16((uint16)Channels); U32(SampleRate); U32(SampleRate * Channels * 2); U16((uint16)(Channels * 2)); U16(16);
			W.Append((const uint8*)"data", 4); U32(Bytes);
			W.Append(reinterpret_cast<const uint8*>(Pcm.GetData()), Bytes);
			FFileHelper::SaveArrayToFile(W, *Path);
		};
		const FString Out = FPaths::ProjectSavedDir() / TEXT("FD2Audio");
		for (int32 Id = 0; Id < Host->Data().Music.Num(); ++Id)
		{
			const TArray<uint8> Song = Host->Data().Music.Entry(Id);
			if (Song.Num() < 64) continue;
			FD2::FMusicSynth Synth(Rate, Lib);
			Synth.Start(Song, 1);
			TArray<int16> Pcm;
			Pcm.SetNumZeroed(Rate * DumpSeconds * 2);
			Synth.Render(Pcm.GetData(), Rate * DumpSeconds);
			SaveWav(Out / FString::Printf(TEXT("bgm_%02d.wav"), Id), Pcm, Rate, 2);
		}
		const TArray<uint8> Bank = Host->Data().Other.Entry(0x1f);
		for (int32 I = 0; Bank.Num() > 10 && 6 + I * 4 + 8 <= Bank.Num(); ++I)
		{
			const int32 P = 6 + I * 4;
			const int32 A = Bank[P] | (Bank[P + 1] << 8) | (Bank[P + 2] << 16) | (Bank[P + 3] << 24);
			const int32 B = Bank[P + 4] | (Bank[P + 5] << 8) | (Bank[P + 6] << 16) | (Bank[P + 7] << 24);
			if (I > 0 && P >= (Bank[6] | (Bank[7] << 8))) break;
			if (A <= 0 || B <= A || B > Bank.Num()) continue;
			TArray<int16> Pcm;
			for (int32 K = A; K < B; ++K) Pcm.Add((int16)((Bank[K] - 128) << 8));
			SaveWav(Out / FString::Printf(TEXT("sfx_1f_%02d.wav"), I), Pcm, 11025, 1);
		}
		UE_LOG(LogTemp, Display, TEXT("FD2 audio dumped to %s"), *Out);
	}

	MusicAudio = UGameplayStatics::CreateSound2D(this, MusicWave, 1.f, 1.f, 0.f, nullptr, false, false);
	SfxAudio = UGameplayStatics::CreateSound2D(this, SfxWave, 1.f, 1.f, 0.f, nullptr, false, false);
	if (MusicAudio) MusicAudio->Play();
	if (SfxAudio) SfxAudio->Play();
}

void AFD2Director::PumpAudio()
{
	if (!Music || !SfxMix) return;
	for (const FFD2Host::FAudioCue& Q : Host->TakeAudio())
	{
		if (Q.bMusic)
		{
			const bool bOn = Host->Game() && Host->Game()->MusicOn;
			if (Q.A < 0) { Music->SetVolume(Q.A == -2 && Q.B ? 127 : 0, Q.A == -2 ? 1000 : 4000); continue; }
			Music->Start(Host->Data().Music.Entry(Q.A), Q.B);
			if (!bOn || (Q.A != 0x10 && Q.A != 0x11)) Music->SetVolume(0, 0);
			if (bOn) Music->SetVolume(127, 2000);
			continue;
		}
		if (Q.B < 0) { SfxMix->Play(Q.C, {}, 0); continue; }      // stop what sounds there
		const TArray<uint8> Bank = Host->Data().Other.Entry(Q.A);
		const TConstArrayView<uint8> Sample = FD2::BankSample(Bank, Q.B);
		if (Sample.Num()) SfxMix->Play(Q.C, Sample, Q.Times);
	}
}
