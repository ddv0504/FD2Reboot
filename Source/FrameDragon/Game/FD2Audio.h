#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "FD2Audio.generated.h"

struct _opl3_chip;

UCLASS()
class FRAMEDRAGON_API UFD2StreamWave : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	// Audio render thread: fill Frames stereo int16 frames.
	TFunction<void(int16* Out, int32 Frames)> Render;

	void Setup(int32 Rate);
	// int16 interleaved stereo (USoundWave's default generated format)
	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;
};

namespace FD2
{
	class FData;

	// Sample I of a sound bank of FDOTHER: 'LLLLLL', u32 offsets, sample I = [off[I], off[I + 1]); empty: there is none
	TConstArrayView<uint8> BankSample(const TArray<uint8>& Bank, int32 I);

	class FSfxMixer
	{
	public:
		// four times that: the engine fetches 4800 frames at a time, at this rate 54 ms, so that a sound comes no later than from the original's buffers of 93 ms
		static constexpr int32 Rate = 88200;
		// Samples = 8-bit unsigned, 11025 Hz; none: silence
		void Play(int32 Channel, TConstArrayView<uint8> Samples, int32 Times);
		void Render(int16* Out, int32 Frames);

	private:
		struct FVoice { TArray<int16> Pcm; int32 Pos = 0; };   // 22050 Hz
		FCriticalSection Lock;
		FVoice Voices[2];
		int32 Last = 0, Now = 0, Step = 0;
	};

	class FMusicSynth
	{
	public:
		FMusicSynth(int32 InRate, const TArray<uint8>& TimbreLib);
		~FMusicSynth();
		// Song = one FDMUS entry (FORM XDIR / CAT XMID), Loops 0 = for ever; it begins at full volume
		void Start(const TArray<uint8>& InSong, int32 InLoops);
		// AIL_set_sequence_volume(seq, Volume 0..127, Ms)
		void SetVolume(int32 InVolume, int32 Ms);
		void Render(int16* Out, int32 Frames);
		void Tick();                                 // 1/120 s of the song; Render calls it
		TFunction<void(int32 R, uint8 V)> OnReg;     // for the comparison with the original

	private:
		struct FChannel { int32 Program = 0, Volume = 127, Mod = 0, Sustain = 0, Bend = 0, Voices = 0, Song = -1; const uint8* Timbre = nullptr; };
		struct FSlot { bool bUsed = false, bHeld = false; int32 Voice = -1, Channel = 0, Key = 0, Pitch = 0, Transpose = 0, Velocity = 0; const uint8* Timbre = nullptr; uint8 KeyOn = 0, Block = 0; };
		struct FNote { int32 Channel = -1, Key = 0, Time = 0; };

		void Sequence();
		void Send(uint8 Status, uint8 A, uint8 B);
		void Flush();
		bool StopNotes();
		void SendVolumes();
		int32 Vlq();
		void NoteOn(int32 Ch, int32 Key, int32 Vel);
		void NoteOff(int32 Ch, int32 Key);
		void Release(FSlot& S);
		void Give(FSlot& S, int32 Voice);
		void Update(FSlot& S, uint8 What);
		void Reg(int32 R, uint8 V);

		FCriticalSection Lock;
		_opl3_chip* Chip = nullptr;
		int32 Rate;
		double TickAcc = 0;
		TArray<uint8> Lib, Song, Queue;              // Queue = messages (3 bytes each) for the driver
		TMap<int32, const uint8*> Timbres;           // bank << 8 | program: what the songs so far have loaded from Lib
		// sequencer
		bool bPlaying = false;
		int32 Begin = 0, Pos = 0, Wait = 0, Loops = 0, Count = 0, Pause = 0;
		int32 Volume = 127, Target = 127, Accum = 0, Period = 0;
		FNote Notes[32];
		// driver
		FChannel Channels[16];
		FSlot Slots[20];
		bool Busy[18] = {};
		int32 LastVoice = -1;
	};
}
