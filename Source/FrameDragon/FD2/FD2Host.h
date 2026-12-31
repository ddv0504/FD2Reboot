// Runs the ported FD2 logic on its own thread in strict lockstep with the game thread:
// the game thread only runs while the logic thread is blocked in Yield(), so the
// presentation can read FGame state without locks.
#pragma once

#include "CoreMinimal.h"
#include "HAL/Runnable.h"
#include "FD2Game.h"

class FRunnableThread;
class FEvent;

class FRAMEDRAGON_API FFD2Host : public FD2::IHost, public FRunnable
{
public:
	FFD2Host();
	virtual ~FFD2Host() override;

	bool Start(FString& OutError);
	void Shutdown();
	// Game thread, once per frame.
	void Tick(float DeltaSeconds);
	void PushKey(uint8 Scan, uint8 Ascii);
	void SetFastForward(bool bOn) { bFast = bOn; }
	static constexpr double BaseSpeed = 1.5;   // Remake (user 12/31 "게임 진행 기본속도를 현재 1.5배로 확정"): how much faster than the original clock normal play runs
	// development menu: speed 1 .. 8 (times BaseSpeed), an order for DevDo (waits until the map waits for the player), a chapter to go to at once
	double GetSpeed() const { return Speed; }
	void StepSpeed(int32 Dir) { Speed = Dir > 0 ? (Speed >= 8 ? 1 : Speed * 2) : (Speed <= 1 ? 8 : Speed / 2); }
	void Order(const FString& What) { DebugQueue.AddUnique(TEXT("dev ") + What); }
	void GoToStage(int32 S);
	void CycleLanguage();
	virtual void SetLanguage(FD2::ELang L) override;
	virtual void SetAwaitingInput(bool bOn) override { bAwaitingInput = bOn; if (bOn) ReplayAsked = ReplayClock; }
	virtual bool SkipIntro() override;
	virtual bool PollDebug(FString& Out) override;

	FD2::FGame* Game() const { return GamePtr.Get(); }
	FD2::FData& Data() { return GameData; }
	bool IsReplay() const { return Replay.Num() > 0; }
	bool IsRunning() const { return Thread != nullptr && !bFinished; }
	bool IsWaitingForKey() const { return bWantKey; }
	bool IsAutomated() const { return !bPressing && AutoLines.Num() > 0 && AutoLine < AutoLines.Num(); }
	const FString& LastError() const { return Error; }

	// automation (-FD2Auto=<file>, -FD2Speed=<x>)
	TFunction<void(const FString&)> OnScreenshot;
	TFunction<void()> OnQuitRequested;
	TFunction<void(int32)> OnZoomStep;
	TFunction<void(const FString&)> OnPress;

	// IHost
	virtual void Wait(double Seconds) override;
	virtual void WaitForKey() override;
	virtual bool KeyHit() override;
	virtual uint16 ReadKey() override;
	virtual void FlushKeys() override;
	virtual double Now() override;
	virtual void OnMusic(int32 Id, int32 Loops) override;
	virtual void OnMusicSwitch(bool bOn) override { AudioQueue.Add({ true, -2, bOn, 0 }); }
	virtual void OnSfx(int32 Entry, int32 Id, int32 Channel, int32 Loops) override;
	virtual void Screenshot(const FString& Name) override { if (OnScreenshot) OnScreenshot(Name); }

	// Sound cues queued by the logic thread (lockstep: drained on the game thread after Tick).
	struct FAudioCue { bool bMusic; int32 A, B, C, Times = 1; };   // music: Id, Loops / sfx: Entry, Id, Channel
	TArray<FAudioCue> TakeAudio() { return MoveTemp(AudioQueue); }
	virtual bool ReadSave(TArray<uint8>& Out) override;
	virtual bool WriteSave(const TArray<uint8>& In) override;

	// FRunnable
	virtual uint32 Run() override;

private:
	void Yield();
	void TickAutomation(float DeltaSeconds);

	FD2::FData GameData;
	TUniquePtr<FD2::FGame> GamePtr;
	FRunnableThread* Thread = nullptr;
	FEvent* LogicGo = nullptr;
	FEvent* HostGo = nullptr;
	volatile bool bQuit = false;
	volatile bool bFinished = false;
	double WakeTime = 0;
	bool bWantKey = false;
	bool bAwaitingInput = false;
	bool bFast = false;
	bool bGo = false;          // GoToStage: the logic leaves what it is doing
	double Speed = 1.0;
	TArray<uint16> Keys;
	TArray<FAudioCue> AudioQueue;
	FString Error;
	FString SavePath;

	void ReplayWait(double Seconds);
	uint16 ReplayKey();
	TArray<FString> Replay;
	int32 ReplayNext = 0, ShotFrom = MAX_int32, ShotTo = -1;
	double ReplayClock = 0, ReplayAsked = 0, ReplayLast = 0;

	// automation
	TArray<FString> AutoLines;
	int32 AutoLine = 0;
	double AutoWaitUntil = 0;
	bool bAutoWaitIdle = false;
	bool bPressing = false;    // "press": goes through Slate and the overlay like real input
	bool bAdvancing = false;   // "advance [times] [face]": Enter through dialogue until the map cursor takes input or this face speaks
	int32 AdvanceLeft = 0, AdvanceTo = -1;
	FString FilmName;          // "film"
	double FilmStep = 0, FilmNext = 0;
	FString WaitFor;           // "waitfor battle|map [seconds]"
	TArray<FString> DebugQueue;
	double WaitForUntil = 0;
};
