#include "FD2Host.h"

#include "HAL/RunnableThread.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/FileManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFD2Host, Log, All);

// Remake (user 11/01 "intro 애니메이션 스킵 기능"): -FD2NoIntro, or [FD2] SkipIntro=True to never show the opening
bool FFD2Host::SkipIntro()
{
	bool bSkip = FParse::Param(FCommandLine::Get(), TEXT("FD2NoIntro"));
	if (!bSkip && GConfig) GConfig->GetBool(TEXT("FD2"), TEXT("SkipIntro"), bSkip, GGameIni);
	return bSkip;
}

FFD2Host::FFD2Host()
{
	LogicGo = FPlatformProcess::GetSynchEventFromPool(false);
	HostGo = FPlatformProcess::GetSynchEventFromPool(false);
	SavePath = FPaths::ProjectSavedDir() / TEXT("FD2/FD2.SAV");
	FParse::Value(FCommandLine::Get(), TEXT("FD2Save="), SavePath);   // tests play with a save of their own
	FParse::Value(FCommandLine::Get(), TEXT("FD2Speed="), Speed);
	if (Speed <= 0) Speed = 1.0;
}

FFD2Host::~FFD2Host()
{
	Shutdown();
	FPlatformProcess::ReturnSynchEventToPool(LogicGo);
	FPlatformProcess::ReturnSynchEventToPool(HostGo);
}

bool FFD2Host::Start(FString& OutError)
{
	const FString Dir = FD2::FindGameDir();
	if (!GameData.Load(Dir, OutError))
	{
		Error = OutError;
		UE_LOG(LogFD2Host, Error, TEXT("FD2 data: %s"), *OutError);
		return false;
	}
	GamePtr = MakeUnique<FD2::FGame>(GameData, *this);
	{
		FString LangText;
		int32 Saved = (int32)FD2::ELang::ZhHant;      // the original's language (user 12/31, star 02-3); the choice in the title menu is kept in language.txt
		if (FFileHelper::LoadFileToString(LangText, *(FPaths::ProjectSavedDir() / TEXT("FD2/language.txt")))) Saved = FCString::Atoi(*LangText);
		FParse::Value(FCommandLine::Get(), TEXT("FD2Lang="), Saved);
		GameData.SetLanguage((FD2::ELang)FMath::Clamp(Saved, 0, (int32)FD2::ELang::Count - 1));
	}

	if (FParse::Value(FCommandLine::Get(), TEXT("FD2Stage="), GamePtr->DevStage)) --GamePtr->DevStage;   // 1 .. 30

	FString AutoFile;
	if (FParse::Value(FCommandLine::Get(), TEXT("FD2Auto="), AutoFile))
	{
		FString Body;
		if (FFileHelper::LoadFileToString(Body, *AutoFile)) Body.ParseIntoArrayLines(AutoLines, true);
		UE_LOG(LogFD2Host, Log, TEXT("automation: %d lines from %s"), AutoLines.Num(), *AutoFile);
	}

	if (FParse::Value(FCommandLine::Get(), TEXT("FD2Keys="), AutoFile) && FFileHelper::LoadFileToStringArray(Replay, *AutoFile))
	{
		FString Range, To;
		if (FParse::Value(FCommandLine::Get(), TEXT("FD2ShotKeys="), Range, false) && Range.Split(TEXT(","), &Range, &To)) { ShotFrom = FCString::Atoi(*Range); ShotTo = FCString::Atoi(*To); }
		GamePtr->DrawTime = 0;
		GamePtr->bMaySkip = false;
	}

	bQuit = false;
	bFinished = false;
	WakeTime = 0;
	Thread = FRunnableThread::Create(this, TEXT("FD2Logic"), 8 * 1024 * 1024, TPri_Normal);
	return Thread != nullptr;
}

void FFD2Host::Shutdown()
{
	if (!Thread) return;
	bQuit = true;
	if (!bFinished)
	{
		LogicGo->Trigger();
		HostGo->Wait(5000);
	}
	Thread->WaitForCompletion();
	delete Thread;
	Thread = nullptr;
}

uint32 FFD2Host::Run()
{
	LogicGo->Wait();
	try
	{
		if (!bQuit) GamePtr->Main();
	}
	catch (const FD2::FQuit&)
	{
	}
	bFinished = true;
	HostGo->Trigger();
	return 0;
}

void FFD2Host::Yield()
{
	HostGo->Trigger();
	LogicGo->Wait();
	if (bQuit) throw FD2::FQuit();
	if (bGo) { bGo = false; throw FD2::FReturnToTitle(); }
}

void FFD2Host::GoToStage(int32 S)
{
	if (!GamePtr || !Thread || bFinished) return;
	if (GamePtr->U == GamePtr->BattleUnits && GamePtr->bHaveState && GamePtr->bDevOwnParty) GamePtr->SyncRoster();
	GamePtr->DevStage = S;
	DebugQueue.Reset();
	Keys.Reset();
	bGo = true;
}

bool FFD2Host::PollDebug(FString& Out)
{
	if (DebugQueue.Num() == 0 || (DebugQueue[0].StartsWith(TEXT("dev ")) && GamePtr->UI.Waiting != FD2::EWait::Map)) return false;
	Out = DebugQueue[0];
	DebugQueue.RemoveAt(0);
	if (Out == TEXT("dev win")) PushKey(0xfe, 0);           // any key: the main loop looks at the result after one
	return true;
}

void FFD2Host::Tick(float DeltaSeconds)
{
	TickAutomation(DeltaSeconds);
	if (Replay.Num() > 0 && bFinished && OnQuitRequested) OnQuitRequested();
	if (!Thread || bFinished) return;
	const double T = Now();
	if (T < WakeTime && !bGo) return;
	if (bWantKey && Keys.Num() == 0 && !bGo) return;
	// hand the frame to the logic thread until it blocks again
	LogicGo->Trigger();
	HostGo->Wait();
}

void FFD2Host::PushKey(uint8 Scan, uint8 Ascii)
{
	if (Keys.Num() < 16) Keys.Add((uint16)((Scan << 8) | Ascii));
}

void FFD2Host::ReplayWait(double Seconds)
{
	if (GamePtr->UI.Main == FD2::EPanel::Title)
	{
		GamePtr->Clock -= Seconds / FD2::TickTime;   // the recorded game has no title
		return;
	}
	const bool bShot = Seconds > 0 && ReplayNext >= ShotFrom && ReplayNext <= ShotTo;
	const FString Name = FString::Printf(TEXT("k%04d_%07.2f"), ReplayNext, (ReplayClock - ReplayLast) / FD2::TickTime);
	ReplayClock += Seconds;
	if (!bShot) return;
	for (int32 K = 0; K < 3; ++K)
	{
		// drawn in the first frame, taken in the second; the very first picture has to load everything
		if (K == 1) Screenshot(Name);
		WakeTime = K == 0 && ReplayNext == ShotFrom && ReplayClock - Seconds == ReplayLast ? Now() + 1.5 : 0;
		Yield();
	}
}

uint16 FFD2Host::ReplayKey()
{
	if (GamePtr->UI.Main == FD2::EPanel::Title && ReplayNext == 0)
	{
		GamePtr->Clock = FMath::FloorToDouble(GamePtr->Clock);
		GamePtr->FrameTick = GamePtr->Tick();   // as in the recorded game
		FString Save;                           // a game with a save of its own goes on from there
		if (GamePtr->UI.TitleSel == 0 && FParse::Value(FCommandLine::Get(), TEXT("FD2Save="), Save)) return FD2::SC_Down << 8;
		return FD2::SC_Enter << 8 | '\r';
	}
	TArray<FString> K;
	if (Replay.IsValidIndex(ReplayNext)) Replay[ReplayNext].ParseIntoArrayWS(K);
	if (K.Num() < 3 || ReplayNext >= ShotTo + 1) throw FD2::FQuit();
	++ReplayNext;
	if (K.Num() > 3) GamePtr->Poke(K[3]);
	ReplayClock = ReplayLast = (FMath::FloorToDouble(ReplayAsked / FD2::TickTime + 1e-3) + 2) * FD2::TickTime;
	GamePtr->Clock = FMath::FloorToDouble(GamePtr->Clock + 1e-3);
	GamePtr->Seed = (uint16)FCString::Atoi(*K[2]);
	const uint8 Scan = (uint8)FCString::Atoi(*K[1]);
	return Scan << 8 | (Scan == FD2::SC_Enter ? '\r' : Scan == FD2::SC_Space ? ' ' : Scan == FD2::SC_Esc ? 27 : 0);
}

void FFD2Host::Wait(double Seconds)
{
	if (Replay.Num() > 0) return ReplayWait(Seconds);
	double Scale = BaseSpeed * Speed * (bFast ? 6.0 : 1.0);
	// Counted from the end of the wait before, or each one would last until the next frame after it and all animations would drag.
	// Steps shorter than a frame are left out when their time is already over.
	const double T = Now();
	WakeTime = (T - WakeTime < 0.05 ? WakeTime : T) + Seconds / Scale;
	if (Seconds > 0 && WakeTime <= T) return;
	bWantKey = false;
	Yield();
}

void FFD2Host::WaitForKey()
{
	WakeTime = 0;
	bWantKey = true;
	Yield();
	bWantKey = false;
}

bool FFD2Host::KeyHit()
{
	if (Replay.Num() > 0) return bAwaitingInput && (GamePtr->UI.Main == FD2::EPanel::Title || ReplayClock - ReplayAsked > 0.1);
	return Keys.Num() > 0;
}

uint16 FFD2Host::ReadKey()
{
	if (Replay.Num() > 0) return ReplayKey();
	while (Keys.Num() == 0) WaitForKey();
	const uint16 K = Keys[0];
	Keys.RemoveAt(0);
	return K;
}

void FFD2Host::FlushKeys()
{
	Keys.Reset();
}

double FFD2Host::Now()
{
	return FPlatformTime::Seconds();
}

void FFD2Host::OnMusic(int32 Id, int32 Loops)
{
	AudioQueue.Add({ true, Id, Loops, 0 });
}

void FFD2Host::SetLanguage(FD2::ELang L)
{
	GameData.SetLanguage(L);
	IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("FD2")), true);
	FFileHelper::SaveStringToFile(FString::FromInt((int32)L), *(FPaths::ProjectSavedDir() / TEXT("FD2/language.txt")));
	if (GamePtr) GamePtr->Touch();
}

void FFD2Host::CycleLanguage()
{
	SetLanguage((FD2::ELang)(((int32)GameData.Language() + 1) % (int32)FD2::ELang::Count));
}

void FFD2Host::OnSfx(int32 Entry, int32 Id, int32 Channel, int32 Loops)
{
	if (AudioQueue.Num() < 64) AudioQueue.Add({ false, Entry, Id, Channel, Loops });
}

bool FFD2Host::ReadSave(TArray<uint8>& Out)
{
	if (FFileHelper::LoadFileToArray(Out, *SavePath)) return true;
	// fall back to the original installation's save (read-only)
	return FFileHelper::LoadFileToArray(Out, *(GameData.Dir() / TEXT("FD2.SAV")));
}

bool FFD2Host::WriteSave(const TArray<uint8>& In)
{
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(SavePath), true);
	return FFileHelper::SaveArrayToFile(In, *SavePath);
}

static bool ScanFromName(const FString& Name, uint8& Scan, uint8& Ascii)
{
	struct FMap { const TCHAR* N; uint8 S; uint8 A; };
	static const FMap Table[] = {
		{ TEXT("Up"), 0x48, 0 }, { TEXT("Down"), 0x50, 0 }, { TEXT("Left"), 0x4b, 0 }, { TEXT("Right"), 0x4d, 0 },
		{ TEXT("Enter"), 0x1c, '\r' }, { TEXT("Space"), 0x39, ' ' }, { TEXT("Esc"), 0x01, 27 }, { TEXT("F1"), 0x3b, 0 },
		{ TEXT("F2"), 0x3c, 0 }, { TEXT("Z"), 0x2c, 'z' },
	};
	for (const FMap& M : Table)
	{
		if (Name.Equals(M.N, ESearchCase::IgnoreCase)) { Scan = M.S; Ascii = M.A; return true; }
	}
	if (Name.StartsWith(TEXT("0x"))) { Scan = (uint8)FParse::HexNumber(*Name); Ascii = 0; return true; }
	return false;
}

void FFD2Host::TickAutomation(float DeltaSeconds)
{
	if (AutoLine >= AutoLines.Num()) return;
	const double T = Now();
	if (!FilmName.IsEmpty() && T >= FilmNext && OnScreenshot)
	{
		FilmNext = T + FilmStep;
		OnScreenshot(FString::Printf(TEXT("%s_%010lld"), *FilmName, (int64)(T * 1000)));
	}
	if (T < AutoWaitUntil) return;
	if (!WaitFor.IsEmpty())
	{
		const FD2::FGame* G = GamePtr.Get();
		bool bMet = false;
		if (G && WaitFor == TEXT("battle")) bMet = G->UI.Main == FD2::EPanel::Battle && G->UI.Fade < 0.05f;
		else if (G && WaitFor == TEXT("talk")) bMet = G->UI.bSkipHint && G->UI.Waiting == FD2::EWait::Talk;
		else if (G && WaitFor == TEXT("map")) bMet = (bWantKey || bAwaitingInput) && Keys.Num() == 0 && G->UI.Waiting == FD2::EWait::Map;   // still Map while a debug scene plays
		if (!bMet && T < WaitForUntil) return;
		WaitFor.Reset();
	}
	if (bAdvancing)
	{
		if (!((bWantKey || bAwaitingInput) && Keys.Num() == 0)) return;
		bool bThere = false;
		if (GamePtr && AdvanceTo >= 0) for (const FD2::FUiLayer& L : GamePtr->UI.Layers) for (const FD2::FUiItem& I : L.Items) bThere |= I.Kind == FD2::FUiItem::Face && I.A == AdvanceTo;
		if (bThere || (GamePtr && GamePtr->UI.Waiting == FD2::EWait::Map) || AdvanceLeft-- <= 0)
		{
			bAdvancing = false;
		}
		else
		{
			PushKey(0x1c, '\r');
			AutoWaitUntil = T + 0.05;
			return;
		}
	}
	if (bAutoWaitIdle)
	{
		// wait until the logic is blocked on input with an empty queue
		if (!((bWantKey || bAwaitingInput) && Keys.Num() == 0)) return;
		bAutoWaitIdle = false;
	}
	while (AutoLine < AutoLines.Num())
	{
		FString Line = AutoLines[AutoLine++].TrimStartAndEnd();
		if (Line.IsEmpty() || Line.StartsWith(TEXT("#"))) continue;
		TArray<FString> Parts;
		Line.ParseIntoArrayWS(Parts);
		const FString Cmd = Parts[0].ToLower();
		if (Cmd == TEXT("wait"))
		{
			AutoWaitUntil = T + (Parts.Num() > 1 ? FCString::Atod(*Parts[1]) : 1.0);
			return;
		}
		if (Cmd == TEXT("debug") && Parts.Num() > 1)
		{
			DebugQueue.Add(Line.RightChop(6).TrimStartAndEnd());
			AutoWaitUntil = T + 0.2;
			return;
		}
		if (Cmd == TEXT("waitfor") && Parts.Num() > 1)
		{
			WaitFor = Parts[1].ToLower();
			WaitForUntil = T + (Parts.Num() > 2 ? FCString::Atod(*Parts[2]) : 60.0);
			return;
		}
		if (Cmd == TEXT("advance"))
		{
			bAdvancing = true;
			AdvanceLeft = Parts.Num() > 1 ? FCString::Atoi(*Parts[1]) : 300;
			AdvanceTo = Parts.Num() > 2 ? FCString::Atoi(*Parts[2]) : -1;
			return;
		}
		if (Cmd == TEXT("film") && Parts.Num() > 1)
		{
			// "film <name> <pictures per second>" beside the lines that follow, named after the clock in ms; "film off"
			FilmName = Parts.Num() > 2 ? Parts[1] : FString();
			FilmStep = Parts.Num() > 2 ? 1.0 / FCString::Atod(*Parts[2]) : 0;
			continue;
		}
		if (Cmd == TEXT("idle"))
		{
			bAutoWaitIdle = true;
			return;
		}
		if (Cmd == TEXT("key") || Cmd == TEXT("keys"))
		{
			for (int32 I = 1; I < Parts.Num(); ++I)
			{
				int32 Repeat = 1;
				FString Name = Parts[I];
				FString L, R;
				if (Name.Split(TEXT("*"), &L, &R)) { Name = L; Repeat = FCString::Atoi(*R); }
				uint8 S = 0, A = 0;
				if (ScanFromName(Name, S, A)) for (int32 K = 0; K < Repeat; ++K) PushKey(S, A);
			}
			AutoWaitUntil = T + 0.15;
			return;
		}
		if (Cmd == TEXT("press") && Parts.Num() > 1)
		{
			TGuardValue<bool> Real(bPressing, true);
			if (OnPress) OnPress(Parts[1]);
			AutoWaitUntil = T + 0.15;
			return;
		}
		if (Cmd == TEXT("fast"))
		{
			bFast = Parts.Num() > 1 && Parts[1] == TEXT("1");
			continue;
		}
		if (Cmd == TEXT("shot"))
		{
			if (OnScreenshot) OnScreenshot(Parts.Num() > 1 ? Parts[1] : FString::Printf(TEXT("shot%d"), AutoLine));
			AutoWaitUntil = T + (Parts.Num() > 2 ? FCString::Atod(*Parts[2]) : 0.6);
			return;
		}
		if (Cmd == TEXT("zoom") && Parts.Num() > 1)
		{
			if (OnZoomStep) OnZoomStep(FCString::Atoi(*Parts[1]));
			AutoWaitUntil = T + 0.3;
			return;
		}
		if (Cmd == TEXT("quit"))
		{
			if (OnQuitRequested) OnQuitRequested();
			return;
		}
	}
}
