#include "FD2Audio.h"

THIRD_PARTY_INCLUDES_START
#include "../ThirdParty/NukedOPL3/opl3.h"
THIRD_PARTY_INCLUDES_END

DEFINE_LOG_CATEGORY_STATIC(LogFD2Audio, Log, All);

void UFD2StreamWave::Setup(int32 Rate)
{
	SetSampleRate(Rate);
	NumChannels = 2;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
	SoundGroup = SOUNDGROUP_Default;
	bCanProcessAsync = true;
}

int32 UFD2StreamWave::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	const int32 Frames = NumSamples / 2;
	OutAudio.SetNumUninitialized(Frames * 2 * sizeof(int16));
	int16* Out = reinterpret_cast<int16*>(OutAudio.GetData());
	if (Render) Render(Out, Frames);
	else FMemory::Memzero(Out, Frames * 2 * sizeof(int16));
	return Frames * 2;
}

namespace FD2
{
	// ------------------------------------------------------------------ sound effects

	TConstArrayView<uint8> BankSample(const TArray<uint8>& Bank, int32 I)
	{
		if (Bank.Num() < 14 || Bank[0] != 'L' || I < 0) return {};
		auto Off = [&](int32 K) { const int32 P = 6 + K * 4; return P + 4 <= Bank.Num() ? (int32)(Bank[P] | (Bank[P + 1] << 8) | (Bank[P + 2] << 16) | (Bank[P + 3] << 24)) : Bank.Num(); };
		const int32 Count = (Off(0) - 6) / 4;
		if (I >= Count) return {};
		const int32 Start = Off(I), End = I + 1 < Count ? FMath::Min(Off(I + 1), Bank.Num()) : Bank.Num();
		if (Start < 0 || Start >= End) return {};
		return TConstArrayView<uint8>(&Bank[Start], End - Start);
	}

	void FSfxMixer::Play(int32 Channel, TConstArrayView<uint8> Samples, int32 Times)
	{
		FScopeLock L(&Lock);
		FVoice& V = Voices[Channel & 1];
		V.Pcm.Reset();
		V.Pos = 0;
		for (int32 T = 0; T < Times; ++T)
			for (int32 I = 1; I < Samples.Num() * 2; ++I)      // each sample twice, but where a repetition or a buffer of 2048 begins it comes once
			{
				if (V.Pcm.Num() % 2048 == 0) I |= 1;
				V.Pcm.Add((int16)((Samples[I / 2] - 128) * 202));      // 256 * 101 / 128
			}
	}

	void FSfxMixer::Render(int16* Out, int32 Frames)
	{
		FScopeLock L(&Lock);
		for (int32 F = 0; F < Frames; ++F)
		{
			if (Step == 0)
			{
				Last = Now;
				Now = 0;
				for (FVoice& V : Voices) if (V.Pos < V.Pcm.Num()) Now += V.Pcm[V.Pos++];
				Now = FMath::Clamp(Now, -32768, 32767) & ~0xff;
			}
			Step = (Step + 1) & 3;
			Out[F * 2] = Out[F * 2 + 1] = (int16)(Last + (Now - Last) * (Step ? Step : 4) / 4);
		}
	}

	// ------------------------------------------------------------------ music

	namespace
	{
		uint32 Le32(const uint8* P) { return (uint32)P[0] | ((uint32)P[1] << 8) | ((uint32)P[2] << 16) | ((uint32)P[3] << 24); }

		int32 Chunk(const TArray<uint8>& Song, const char* Id)
		{
			for (int32 I = 0; I + 8 <= Song.Num(); ++I) if (!FMemory::Memcmp(&Song[I], Id, 4)) return I + 8;
			return -1;
		}
	}

	FMusicSynth::FMusicSynth(int32 InRate, const TArray<uint8>& TimbreLib) : Rate(InRate), Lib(TimbreLib)
	{
		Chip = new opl3_chip;
		OPL3_Reset(Chip, (uint32)Rate);
		Reg(0x105, 1);         // OPL3 mode
		Reg(0x01, 0x20);
		Reg(0xBD, 0xC0);       // deep tremolo and vibrato
	}

	FMusicSynth::~FMusicSynth()
	{
		delete Chip;
	}

	void FMusicSynth::Reg(int32 R, uint8 V)
	{
		OPL3_WriteRegBuffered(Chip, (uint16)R, V);     // 40 us apart like on the real port: a voice taken away is off for a moment
		if (OnReg) OnReg(R, V);
	}

	void FMusicSynth::Start(const TArray<uint8>& InSong, int32 InLoops)
	{
		FScopeLock L(&Lock);
		if (bPlaying && StopNotes()) Pause = 6;        // AIL_delay(3): 50 ms for the notes of the old song
		else Flush();
		const int32 List = Chunk(InSong, "TIMB"), Events = Chunk(InSong, "EVNT");
		// its timbres: {program, bank} each; Lib = {program, bank, u32 offset} ... until bank 0xff
		for (int32 I = 0; List >= 0 && I < (InSong[List] | InSong[List + 1] << 8) && List + 3 + I * 2 < InSong.Num(); ++I)
		{
			const int32 Program = InSong[List + 2 + I * 2], Bank = InSong[List + 3 + I * 2];
			const uint8*& T = Timbres.FindOrAdd(Bank << 8 | Program);
			for (int32 P = 0; !T && P + 6 <= Lib.Num() && Lib[P + 1] != 0xff; P += 6)
				if (Lib[P] == Program && Lib[P + 1] == Bank && (int32)Le32(&Lib[P + 2]) + 14 <= Lib.Num()) T = &Lib[Le32(&Lib[P + 2])];
			if (Bank == 0) for (FChannel& C : Channels) if (C.Program == Program) C.Timbre = T;
		}
		if (Events >= 0) { Song = InSong; Begin = Events; }      // an entry without a song: the old one once more
		Pos = Begin;
		Wait = Count = 0;
		Volume = Target = 127;
		Loops = InLoops;
		for (FChannel& C : Channels) C.Song = -1;
		bPlaying = Song.Num() > 0;
	}

	void FMusicSynth::SetVolume(int32 InVolume, int32 Ms)
	{
		FScopeLock L(&Lock);
		Target = InVolume;
		if (Volume == Target) return;
		if (Ms == 0) Volume = Target;
		else { Accum = 0; Period = Ms * 1000 / FMath::Abs(Volume - Target); }
		SendVolumes();
	}

	void FMusicSynth::SendVolumes()
	{
		for (int32 I = 0; I < 16; ++I) if (Channels[I].Song >= 0) Send((uint8)(0xb0 | I), 7, (uint8)Channels[I].Song);
	}

	void FMusicSynth::Render(int16* Out, int32 Frames)
	{
		FScopeLock L(&Lock);
		for (int32 F = 0; F < Frames; ++F)
		{
			TickAcc += 120.0 / Rate;
			if (TickAcc >= 1.0) { Tick(); TickAcc -= 1.0; }
			int16 Buf[2];
			OPL3_GenerateResampled(Chip, Buf);
			for (int32 I = 0; I < 2; ++I) Out[F * 2 + I] = (int16)FMath::Clamp(Buf[I] * 3 / 2, -32768, 32767);      // the card's FM is this much louder than its samples (DOSBox)
		}
	}

	void FMusicSynth::Tick()
	{
		if (Pause == 0 && bPlaying) Sequence();
		if (Pause == 0 || --Pause == 0) Flush();
	}

	int32 FMusicSynth::Vlq()
	{
		int32 V = 0;
		while (Pos < Song.Num())
		{
			const uint8 B = Song[Pos++];
			V = V << 7 | (B & 0x7f);
			if (B < 0x80) break;
		}
		return V;
	}

	void FMusicSynth::Sequence()
	{
		++Count;
		for (FNote& N : Notes)
			if (N.Channel >= 0 && --N.Time <= 0) { Send((uint8)(0x80 | N.Channel), (uint8)N.Key, 0); N.Channel = -1; }
		if (--Wait <= 0)
			while (true)
			{
				if (Pos + 3 > Song.Num()) { StopNotes(); bPlaying = false; return; }
				const uint8 S = Song[Pos], A = Song[Pos + 1], B = Song[Pos + 2];
				if (S < 0x80) { Wait = S; ++Pos; break; }
				if (S == 0xff)
				{
					if (A == 0x2f)
					{
						// from the start again in the next tick; what sounds goes on
						if (Loops && --Loops == 0) { StopNotes(); bPlaying = false; }
						else Pos = Begin;
						return;
					}
					Pos += 2;
					const int32 Len = Vlq();
					Pos += Len;
					continue;
				}
				Send(S, A, B);
				Pos += (S & 0xe0) == 0xc0 ? 2 : 3;     // 0xc0 and 0xd0 have one byte
				if ((S & 0xf0) != 0x90) continue;
				const int32 Time = Vlq();
				for (FNote& N : Notes) if (N.Channel < 0) { N = { S & 15, A, Time }; break; }
			}
		if (Volume == Target) return;
		for (Accum += 8333; Accum >= Period && Volume != Target; Accum -= Period) Volume += Target > Volume ? 1 : -1;
		if (!(Count & 7)) SendVolumes();               // not after the last step: the channels keep the volume before it until the song sets one
	}

	bool FMusicSynth::StopNotes()
	{
		bool bAny = false;
		for (FNote& N : Notes)
			if (N.Channel >= 0) { Send((uint8)(0x80 | N.Channel), (uint8)N.Key, 0); N.Channel = -1; bAny = true; }
		Flush();
		for (int32 I = 0; I < 16; ++I) if (Channels[I].Sustain >= 64) Send((uint8)(0xb0 | I), 64, 0);
		return bAny;
	}

	void FMusicSynth::Send(uint8 Status, uint8 A, uint8 B)
	{
		if ((Status & 0xf0) == 0xb0 && A == 7)
		{
			Channels[Status & 15].Song = B;
			B = (uint8)FMath::Clamp(Volume * B / 127, 0, 127);
		}
		Queue.Append({ Status, A, B });
	}

	// the driver's part (0x3b54): one message after the other
	void FMusicSynth::Flush()
	{
		for (int32 I = 0; I < Queue.Num(); I += 3)
		{
			const int32 Ch = Queue[I] & 15, A = Queue[I + 1], B = Queue[I + 2];
			FChannel& C = Channels[Ch];
			uint8 What = 0;
			switch (Queue[I] & 0xf0)
			{
			case 0x90: if (B) { NoteOn(Ch, A, B); break; } [[fallthrough]];
			case 0x80: NoteOff(Ch, A); break;
			case 0xc0: C.Program = A; C.Timbre = Timbres.FindRef(A); break;
			case 0xe0: C.Bend = (B << 7 | A) - 0x2000; What = 0x01; break;
			case 0xb0:
				if (A == 1) { C.Mod = B; What = 0x80; }
				else if (A == 7) { C.Volume = B; What = 0x40; }
				else if (A == 64)
				{
					C.Sustain = B;
					if (B < 64) for (FSlot& S : Slots) if (S.bUsed && S.Channel == Ch && S.bHeld) NoteOff(Ch, S.Pitch);
				}
				break;
			}
			if (What) for (FSlot& S : Slots) if (S.bUsed && S.Channel == Ch) Update(S, What);
		}
		Queue.Reset();
	}

	void FMusicSynth::NoteOn(int32 Ch, int32 Key, int32 Vel)
	{
		const bool bDrum = Ch == 9;
		const uint8* T = bDrum ? Timbres.FindRef(127 << 8 | Key) : Channels[Ch].Timbre;
		FSlot* S = nullptr;
		for (FSlot& Q : Slots) if (!Q.bUsed) { S = &Q; break; }
		if (!T || !S) return;
		*S = FSlot();
		S->bUsed = true;
		S->Channel = Ch;
		S->Key = Key;
		S->Pitch = bDrum ? T[2] : Key;                 // a drum's timbre holds the pitch it plays, the others a transposition
		S->Transpose = bDrum ? 0 : (int8)T[2];
		S->Velocity = 82 + 3 * (Vel >> 3);
		S->Timbre = T;
		S->KeyOn = 0x20;
		for (int32 I = 0; I < 18; ++I)
		{
			LastVoice = (LastVoice + 1) % 18;
			if (!Busy[LastVoice]) return Give(*S, LastVoice);
		}
		// none is free: from the channel with the most voices, the last of its notes
		FSlot* Victim = nullptr;
		for (FSlot& Q : Slots)
			if (Q.bUsed && Q.Voice >= 0 && (!Victim || Channels[Q.Channel].Voices >= Channels[Victim->Channel].Voices)) Victim = &Q;
		const int32 Voice = Victim->Voice;
		Release(*Victim);
		Give(*S, Voice);
	}

	void FMusicSynth::Give(FSlot& S, int32 Voice)
	{
		S.Voice = Voice;
		Busy[Voice] = true;
		++Channels[S.Channel].Voices;
		Update(S, 0xf9);
	}

	void FMusicSynth::NoteOff(int32 Ch, int32 Key)
	{
		for (FSlot& S : Slots)
			if (S.bUsed && S.Key == Key && S.Channel == Ch)
			{
				if (Channels[Ch].Sustain >= 64) S.bHeld = true;
				else Release(S);
			}
	}

	void FMusicSynth::Release(FSlot& S)
	{
		S.KeyOn = 0;
		Update(S, 0x01);
		--Channels[S.Channel].Voices;
		Busy[S.Voice] = false;
		S.bUsed = false;
	}

	// 0x3184. Timbre: [2] transposition, then 20, 40, 60, 80, E0 of the first operator, C0, the same five of the second
	void FMusicSynth::Update(FSlot& S, uint8 What)
	{
		const FChannel& C = Channels[S.Channel];
		const uint8* T = S.Timbre;
		const int32 Bank = S.Voice >= 9 ? 0x100 : 0, V = Bank + S.Voice % 9, Op = Bank + S.Voice % 9 / 3 * 8 + S.Voice % 3;
		if (What & 0x80)
		{
			const uint8 Vibrato = C.Mod >= 64 ? 0x40 : 0;
			Reg(0x20 + Op, T[3] | Vibrato);
			Reg(0x23 + Op, T[9] | Vibrato);
		}
		if (What & 0x40)
		{
			int32 Loud = C.Volume * 127 * 2 >> 8;
			Loud += Loud > 0;
			Loud = Loud * S.Velocity * 2 >> 8;
			Loud += Loud > 0;
			auto Level = [&](uint8 R, bool bScaled) { const int32 L = 63 - (R & 63); return (uint8)((63 - (bScaled ? L * Loud / 127 : L)) | (R & 0xc0)); };
			Reg(0x40 + Op, Level(T[4], T[8] & 1));     // side by side the first operator is heard too
			Reg(0x43 + Op, Level(T[10], true));
		}
		if (What & 0x20)
		{
			Reg(0x60 + Op, T[5]);
			Reg(0x63 + Op, T[11]);
			Reg(0x80 + Op, T[6]);
			Reg(0x83 + Op, T[12]);
		}
		if (What & 0x10)
		{
			Reg(0xe3 + Op, T[13]);
			Reg(0xe0 + Op, T[7]);
		}
		if (What & 0x08) Reg(0xc0 + V, (T[8] & 0x0f) | 0x30);
		if (!(What & 0x01)) return;
		if (!S.KeyOn) { Reg(0xb0 + V, S.Block & 0xdf); return; }
		// pitch in 1/16 of a semitone, folded into eight octaves; the bend reaches two semitones
		auto Fold = [](int32 X, int32 Octave) { return X < 0 ? (X % Octave + Octave) % Octave : X; };
		int32 N = Fold(S.Pitch + S.Transpose - 24 + 12, 12);
		while (N > 95) N -= 12;
		int32 X = (N * 256 + (C.Bend >> 5) * 2 + 8) >> 4;
		X = Fold(X, 192);
		while (X > 0x5ff) X -= 192;
		int32 Octave = X / 192 - 1, F = FMath::RoundToInt32(689.765 * FMath::Pow(2.0, X % 192 / 192.0));
		if (F > 1023) { F = FMath::RoundToInt32(689.765 * FMath::Pow(2.0, X % 192 / 192.0 - 1)); ++Octave; }
		if (Octave < 0) { ++Octave; F >>= 1; }
		S.Block = (uint8)(S.KeyOn | Octave << 2 | F >> 8);
		Reg(0xa0 + V, (uint8)F);
		Reg(0xb0 + V, S.Block);
	}
}
