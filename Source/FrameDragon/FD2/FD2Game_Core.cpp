// Core helpers, text, map, pathfinding, units and stage setup.
#include "FD2Game.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace FD2
{
	FGame::FGame(FData& InData, IHost& InHost)
		: Data(InData), Host(InHost)
	{
		FMemory::Memzero(BattleUnits, sizeof(BattleUnits));
		FMemory::Memzero(RosterUnits, sizeof(RosterUnits));
		FMemory::Memzero(State, sizeof(State));
		FMemory::Memzero(Flags32, sizeof(Flags32));
		U = BattleUnits;
		ViewW = Data.Exe.S32(0x441a87);
		ViewH = Data.Exe.S32(0x441a8b);
		if (ViewW <= 0) ViewW = 13;
		if (ViewH <= 0) ViewH = 8;
	}

	// ------------------------------------------------------------------ basics
	int32 FGame::Rand()
	{
		uint16 V = (uint16)(Seed + 0x9014);
		V = (uint16)((V << 3) | (V >> 13));
		Seed = V;
		return V;
	}

	void FGame::Delay(int32 Ms)
	{
		Touch();
		WaitSkippable(Ms / 1000.0);
	}

	double FGame::ToTick(int32 N) const
	{
		return FMath::Max(0.0, FMath::FloorToDouble(Clock + 1e-6) + N - Clock) * TickTime;
	}

	void FGame::WaitTick(int32 N)
	{
		Touch();
		WaitSkippable(ToTick(N));
	}

	void FGame::WaitTickOrKey(int32 N)
	{
		for (WaterStep(); N > 0 && !KeyHit(); --N)
		{
			Host.Wait(TickTime);
			++Clock;
			WaterStep();
			Touch();
		}
		FlushKeys();
	}

	void FGame::WaitSkippable(double Seconds)
	{
		if (bSkipTalk) return;
		Clock += Seconds / TickTime;
		if (!bCineSkippable)
		{
			Host.Wait(Seconds);
			return;
		}
		while (Seconds > 0.0 && !bCineSkipped)
		{
			const double Step = FMath::Min(Seconds, 0.03);
			Host.Wait(Step);
			Seconds -= Step;
			if (KeyHit()) { FlushKeys(); bCineSkipped = true; }
		}
	}

	bool FGame::KeyHit()
	{
		return Host.KeyHit();
	}

	void FGame::FlushKeys()
	{
		Host.FlushKeys();
	}

	void FGame::Poke(const FString& What)
	{
		TArray<FString> All, V;
		What.ParseIntoArray(All, TEXT(","));
		for (const FString& W : All)
		{
			if (W.ParseIntoArray(V, TEXT(":")) < 2) continue;
			const int32 A = FCString::Atoi(*V[1]), B = V.Num() > 2 ? FCString::Atoi(*V[2]) : 0;
			if (V[0] == TEXT("r")) Result = A;
			else if (V[0] == TEXT("t")) Turn = A;
			else if (V[0] == TEXT("u") && A >= 0 && A < NU * 0x50) UB()[A] = (uint8)B;
			else if (V[0] == TEXT("f") && A >= 0 && A < 32) Flags32[A] = (uint8)B;
		}
	}

	void FGame::RunDebug(const FString& Cmd)
	{
		TArray<FString> P;
		Cmd.ParseIntoArrayWS(P);
		if (P.Num() == 0) return;
		if (P[0] == TEXT("dev") && P.Num() > 1) { DevDo(P[1]); return; }
		if (P[0] == TEXT("voicelines")) { DumpVoiceLines(); return; }
		if (P[0] == TEXT("townview"))
		{
			// "townview <type 0..2> [spot 0..5] [room picture]": only the picture, for art checks; "townview off" closes it
			UI.Layers.Reset();
			Touch();
			if (P.Num() < 2 || P[1] == TEXT("off")) return;
			uint8 Town[1] = { (uint8)FMath::Clamp(FCString::Atoi(*P[1]), 0, 2) };
			TGuardValue<const uint8*> Table(TownTable, Town);
			TGuardValue<int32> Spot(TownSpot, P.Num() > 2 ? FMath::Clamp(FCString::Atoi(*P[2]), 0, 5) : 0);
			Layer(true);
			TownPicture();
			if (P.Num() > 3) Layer().Pic(0, 0, 0, FCString::Atoi(*P[3]));
			return;
		}
		if (!U || U != BattleUnits) return;
		if (P[0] == TEXT("say") && P.Num() > 1) { Say(FCString::Atoi(*P[1])); bSkipTalk = false; return; }
		if (P[0] == TEXT("poke") && P.Num() > 1) { Poke(P[1]); return; }
		if (P[0] == TEXT("chapter") && P.Num() > 1)
		{
			TArray<uint8> Buf;
			OpenSave(Buf);
			if (Buf[0x312b + 0xa00] != 0xff) TakeSlot(&Buf[0x312b]);
			Stage = FMath::Clamp(FCString::Atoi(*P[1]), 0, 29);
			StageIntro(Stage);
			Music(Data.Exe.U8(0x441e63 + Stage));
			PanelEnabled = 1;
			return;
		}
		if (P[0] == TEXT("state"))
		{
			// one line that says whether two runs left the game in the same state (talk skipped / talk read)
			UE_LOG(LogTemp, Display, TEXT("FD2State stage %d turn %d gold %d units %d %08x roster %d %08x map %08x flags %08x cursor %d,%d scroll %d,%d mode %d fade %.2f music %d"),
				Stage, Turn, Gold, NU, FCrc::MemCrc32(BattleUnits, sizeof(FUnit) * NU), NumRoster, FCrc::MemCrc32(RosterUnits, sizeof(FUnit) * NumRoster),
				FCrc::MemCrc32(Map.GetData(), Map.Num()), FCrc::MemCrc32(Flags32, sizeof(Flags32)), CurX, CurY, ScrollX, ScrollY, CursorMode, UI.Fade, LastMusic);
			return;
		}
		if (P[0] == TEXT("lineup"))
		{
			// "lineup <type>...": the named figures side by side in the map window, one row per direction (art checks; the stage is lost)
			FMemory::Memzero(BattleUnits, sizeof(BattleUnits));
			NU = CursorMode = 0;
			for (int32 K = 1; K < P.Num(); ++K)
			{
				for (int32 D = 0; D < 4 && NU < MaxUnits; ++D)
				{
					FUnit& W = BattleUnits[NU++];
					W.X = (uint8)(ScrollX + K - 1);
					W.Y = (uint8)(ScrollY + 1 + D * 2);
					W.Dir = (uint8)D;
					W.Type = W.Id = (uint8)FCString::Atoi(*P[K]);
				}
			}
			Touch();
			return;
		}
		if (P[0] == TEXT("cells") && P.Num() > 3)
		{
			// "cells <type> <x> <y> [lit]": a figure on every cell with a tile that covers units, all chests open, the view at x, y (art checks; the stage is lost)
			FMemory::Memzero(BattleUnits, sizeof(BattleUnits));
			FMemory::Memset(Flags32, 1, sizeof(Flags32));
			ApplyOpenedChests();
			NU = CursorMode = 0;
			for (int32 I = 0; I < MapW * MapH; ++I)
			{
				const int32 X = I % MapW, Y = I / MapW;
				if (P.Num() > 4) Cell(X, Y)[3] = 0;
				if (!(CellInfo(X, Y).Attr0 & 0x80) || NU >= MaxUnits) continue;
				FUnit& W = BattleUnits[NU++];
				W.X = (uint8)X;
				W.Y = (uint8)Y;
				W.Type = W.Id = (uint8)FCString::Atoi(*P[1]);
			}
			ScrollX = FCString::Atoi(*P[2]);
			ScrollY = FCString::Atoi(*P[3]);
			CurX = ScrollX + 6;
			CurY = ScrollY + 4;
			Touch();
			return;
		}
		if (P[0] == TEXT("names"))
		{
			// unit names for the given figure types (art roster labels)
			for (int32 K = 1; K < P.Num(); ++K)
			{
				FUnit Tmp;
				FMemory::Memzero(&Tmp, sizeof(Tmp));
				Tmp.Type = Tmp.Id = (uint8)FCString::Atoi(*P[K]);
				UE_LOG(LogTemp, Display, TEXT("FD2Name type %d %s"), Tmp.Type, *UnitName(Tmp));
			}
			return;
		}
		if (P[0] == TEXT("roster"))
		{
			// whole enemy / ally roster of the stage, including groups that only spawn later through events
			for (int32 R = 0; R < NumEnemyRoster; ++R)
			{
				const uint8* E = &State[0x83 + R * 0x1a];
				FUnit Tmp;
				FMemory::Memzero(&Tmp, sizeof(Tmp));
				Tmp.Type = E[1];
				Tmp.Id = E[1];
				UE_LOG(LogTemp, Display, TEXT("FD2Roster stage %d rec %d group %d side %d type %d lv %d %s"), Stage, R, State[0x98 + R * 0x1a],
					E[0], E[1], E[4], *UnitName(Tmp));
			}
			for (int32 I = 0; I < NumRoster; ++I)
				UE_LOG(LogTemp, Display, TEXT("FD2Roster party %d type %d %s"), I, RosterUnits[I].Type, *UnitName(RosterUnits[I]));
			return;
		}
		if (P[0] == TEXT("speakers"))
		{
			// roster check: units on the board, then every portrait code of the stage text bank (resolved against them)
			for (int32 I = 0; I < NU; ++I)
				if (U[I].HPMax) UE_LOG(LogTemp, Display, TEXT("FD2Speakers unit %d type %d side %d %s"), I, U[I].Type, U[I].Side, *UnitName(U[I]));
			for (int32 Index = 0; Index < 64; ++Index)
			{
				TArray<FTextChunk> Chunks;
				Data.GetChunks(TextBank, Index, Chunks);
				for (const FTextChunk& Ch : Chunks)
				{
					if (Ch.End == TC_End || Ch.End == TC_Page) continue;
					int32 Portrait = -1, Box = 0, Focus = -1;
					FString Speaker;
					SpeakerFor(Ch.End, Ch.Arg, Portrait, Box, Speaker, Focus);
					UE_LOG(LogTemp, Display, TEXT("FD2Speakers text %d code %d arg %d portrait %d %s"), Index, Ch.End, Ch.Arg, Portrait, *Speaker);
				}
			}
			return;
		}
		if (P[0] == TEXT("talkoff")) { UI.Layers.Reset(); UI.bSkipHint = false; Touch(); return; }
		if (P[0] == TEXT("talk") || P[0] == TEXT("talkframe"))
		{
			const bool bForce = P[0] == TEXT("talkframe");
			const int32 Type_ = P.Num() > 1 ? FCString::Atoi(*P[1]) : -1;
			if (Type_ < 0 || Type_ >= 136)
			{
				UE_LOG(LogTemp, Warning, TEXT("FD2 RunDebug %s: invalid portrait type %d (valid range 0..135), ignoring."), *P[0], Type_);
				return;
			}
			const int32 Picture_ = bForce && P.Num() > 2 ? FMath::Clamp(FCString::Atoi(*P[2]), 0, 3) : 0;
			FTextChunk Ch;
			for (int32 K = bForce ? 3 : 2; K < P.Num(); ++K) Ch.Text += (Ch.Text.IsEmpty() ? TEXT("") : TEXT(" ")) + P[K];
			if (Ch.Text.IsEmpty()) Ch.Text = SysText(Type_ + 1);
			Ch.Letters = bForce ? 0 : Ch.Text.Len();
			UI.Layers.Reset();
			TalkOpen(Type_, 1, -1);
			Type(Ch);
			Face(Picture_);
			Touch();
			return;
		}
		int32 C = UnitAtCursor();
		if (P[0] == TEXT("mapfx") && P.Num() > 4)
		{
			// spell (+ 128 = with its scene; 127 attack before a line item, 126 arrival of a group, 125 quick battle, 124 / 123 rest of
			// all / one), targets, cursor mode, name of the files, status they have, type of the caster. For 125: side the blow comes
			// from (1 left, 2 right, 3 above, 4 below), place in the window (16 * row + column, 0 = cursor), name, weapon, type, HP of the target
			static const int8 Off[9][2] = { { 0, 0 }, { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 } };
			const int32 S = FCString::Atoi(*P[1]), Type = P.Num() > 6 ? FCString::Atoi(*P[6]) : U[0].Type, Status = P.Num() > 5 ? FCString::Atoi(*P[5]) : 0;
			const bool bQuick = S == 125;
			const int32 From = bQuick ? FCString::Atoi(*P[2]) : 3, Far = bQuick ? Data.Item(Status)[11] : 3, N = bQuick ? 1 : FMath::Clamp(FCString::Atoi(*P[2]), 1, 9);
			if (bQuick && FCString::Atoi(*P[3])) CursorTo(ScrollX + FCString::Atoi(*P[3]) % 16, ScrollY + FCString::Atoi(*P[3]) / 16);
			TArray<FUnit> Keep(BattleUnits, NU);
			const TArray<uint8> KeepMap = Map;
			uint8 T[9];
			int32 K = 0;
			C = 0;
			for (int32 I = 0; I < NU; ++I)
			{
				FUnit& W = U[I];
				if (I == C)
				{
					W.X = (uint8)(CurX + (From == 2 ? Far : From < 3 || !bQuick ? -Far : 0));
					W.Y = (uint8)(CurY + (!bQuick || From < 3 ? 0 : From == 3 ? -Far : Far));
					W.Type = (uint8)Type;
					if (Type >= 0x44) W.Side = Side_Enemy;
					if (bQuick)
					{
						for (FUnit::FSlot& Sl : W.Slot) Sl.Flag &= ~0x40;
						W.Slot[0] = { 0x40, (uint8)Status };
					}
					continue;
				}
				if (K >= N) { W.Flags |= UF_Gone; continue; }
				W.Flags &= ~UF_Gone;
				W.X = (uint8)(CurX + Off[K][0]);
				W.Y = (uint8)(CurY + Off[K][1]);
				W.HPMax = (uint16)(40 + K * 170);
				W.HP = (uint16)(P.Num() > 7 ? FCString::Atoi(*P[7]) : W.HPMax / 2);
				if (S > 0x7e) W.Side = Type >= 0x44 ? Side_Player : Side_Enemy;
				if (Status && !bQuick && K % 3 != 2) W.Raw()[Status] |= Status == 5 ? 0x80 : 3;
				T[K++] = (uint8)I;
			}
			U[C].MP = U[C].MPMax = 99;
			if (S == 0x7e) ScrollTo(0, N == 1 ? 0 : 0xf);
			CursorMode = bQuick ? 1 : FCString::Atoi(*P[3]);
			if (bQuick) FaceTowards(C, T[0]);
			WarpX = CurX + 2;
			WarpY = CurY + 1;
			TArray<uint8> Out;
			auto Put = [&](const void* D, int32 Size) { Out.Append((const uint8*)D, Size); };
			const int32 Head[] = { S, C, K, NU, MapW, MapH, Stage, ScrollX, ScrollY, CurX, CurY, CursorMode, TerrainPanel, PanelEnabled, Seed, WarpX, WarpY, ExpGain };
			Put(Head, sizeof(Head));
			Put(T, 9);
			Put(U, sizeof(FUnit) * NU);
			Put(Map.GetData(), Map.Num());
			Redraw(0);
			ResetPhases();
			Host.Wait(0.3);
			Host.Screenshot(P[4] + TEXT("_base"));
			Host.Wait(0.2);
			UE_LOG(LogTemp, Display, TEXT("FD2Fx begin %s"), *P[4]);
			if (S == 0x7e) SpawnGroupFx(N);
			else if (S == 0x7f) SceneAttackAlone(C, K);
			else if (S == 0x7c) RestPlayers();
			else if (S == 0x7b) RestHealAI(T[0]);
			else if (bQuick)
			{
				TGuardValue<uint8> Quick(QuickBattle, 1);
				Battle(C, T[0]);
				ResetFacing();
			}
			else if (S > 0x7f) CastSpell(C, S & 0x7f, K, T, true);
			else MapSpell(C, S, K, T);
			UE_LOG(LogTemp, Display, TEXT("FD2Fx end %s"), *P[4]);
			Put(U, sizeof(FUnit) * NU);
			Put(&ExpGain, 4);
			FFileHelper::SaveArrayToFile(Out, *(FPaths::ProjectSavedDir() / TEXT("FD2Auto") / P[4] + TEXT(".bin")));
			FMemory::Memcpy(U, Keep.GetData(), sizeof(FUnit) * NU);
			Map = KeepMap;
			CursorMode = 1;
			Touch();
			return;
		}
		if (P[0] == TEXT("spell") && P.Num() > 1)
		{
			const int32 SpellId = FCString::Atoi(*P[1]);
			const int32 WantCount = (P.Num() > 2) ? FMath::Max(1, FCString::Atoi(*P[2])) : 1;
			if (P.Num() > 4)
			{
				if (P[4].Compare(TEXT("enemy"), ESearchCase::IgnoreCase) == 0)
				{
					for (int32 I = 0; I < NU; ++I)
					{
						if (!(U[I].Flags & UF_Gone) && U[I].Side == Side_Enemy) { C = I; break; }
					}
				}
				else if (FCString::IsNumeric(*P[4]))
				{
					const int32 ForcedC = FCString::Atoi(*P[4]);
					if (ForcedC >= 0 && ForcedC < NU && !(U[ForcedC].Flags & UF_Gone)) C = ForcedC;
				}
			}
			if (C < 0) return;
			const bool bHeal = P.Num() > 3 && P[3] == TEXT("heal");           // everybody gets full HP, the caster also MP to pay with
			if (bHeal) U[C].MP = U[C].MPMax = FMath::Max<uint16>(U[C].MPMax, 99);
			TArray<uint8> Targets;
			for (int32 I = 0; I < NU; ++I)
			{
				if ((U[I].Flags & UF_Gone) || (U[I].Side == Side_Enemy) == (U[C].Side == Side_Enemy)) continue;
				if (U[I].HP <= 0 || bHeal)
				{
					U[I].HPMax = FMath::Max<uint16>(U[I].HPMax, 150);
					U[I].HP = U[I].HPMax;
				}
				Targets.Add((uint8)I);
				if (Targets.Num() >= WantCount) break;
			}
			if (Targets.Num() > 0)
			{
				SceneSpell(C, SpellId, Targets.Num(), Targets.GetData(), bHeal);
			}
			Touch();
			return;
		}
		int32 Borrowed = -1;
		uint8 BorrowedType = 0;
		if (P[0] == TEXT("battle") && P.Num() > 2 && P[1] == TEXT("type"))
		{
			// "battle type <N> [hero|enemy] [<M>]": the first unit of figure type N fights instead (art checks of every chapter 1
			// character); with no such unit on the map, the first unit of that side wears figure N for this one battle. M: the opponent's figure
			const int32 Want = FCString::Atoi(*P[2]);
			C = -1;
			for (int32 I = 0; I < NU; ++I)
			{
				if (!(U[I].Flags & UF_Gone) && U[I].Type == Want) { C = I; break; }
			}
			if (C < 0 && P.Num() > 3 && (P[3] == TEXT("hero") || P[3] == TEXT("enemy")))
			{
				const bool bEnemy = P[3] == TEXT("enemy");
				for (int32 I = 0; I < NU; ++I)
				{
					if (!(U[I].Flags & UF_Gone) && U[I].HPMax && (U[I].Side == Side_Enemy) == bEnemy) { C = I; break; }
				}
				if (C >= 0)
				{
					Borrowed = C;
					BorrowedType = U[C].Type;
					U[C].Type = (uint8)Want;
				}
			}
			UE_LOG(LogTemp, Display, TEXT("FD2Debug battle type %d -> unit %d%s"), Want, C, Borrowed >= 0 ? TEXT(" (borrowed)") : TEXT(""));
		}
		if (C < 0) return;
		int32 Best = -1, BestD = MAX_int32;
		for (int32 I = 0; I < NU; ++I)
		{
			if ((U[I].Flags & UF_Gone) || (U[I].Side == Side_Enemy) == (U[C].Side == Side_Enemy)) continue;
			const int32 Dist = FMath::Abs(U[I].X - U[C].X) + FMath::Abs(U[I].Y - U[C].Y);
			if (Dist < BestD) { BestD = Dist; Best = I; }
		}
		if (Best >= 0 && P[0] == TEXT("battle"))
		{
			const uint8 BestType = U[Best].Type;
			if (P.Num() > 4) U[Best].Type = (uint8)FCString::Atoi(*P[4]);
			TestBg = P.Num() > 5 ? FCString::Atoi(*P[5]) : 0;
			AnimatedBattle(C, Best);
			TestBg = 0;
			U[Best].Type = BestType;
		}
		if (Borrowed >= 0) U[Borrowed].Type = BorrowedType;
		if (Best < 0) return;
		Touch();
	}

	void FGame::IdleStep()
	{
		if (Tick() - FrameTick > 4)
		{
			FrameB = (FrameB + 1) % 4;
			FrameTick = Tick();
		}
		FrameA = (FrameA + 1) % 4;
	}

	void FGame::AnimCounters()
	{
		IdleStep();
		GroundStep();
	}

	void FGame::UnitStep()
	{
		if (Tick() == ShiverTick) return;
		Shiver ^= 1;
		ShiverTick = Tick();
	}

	void FGame::GroundStep(bool bUnits)
	{
		Look();
		if (bUnits) UnitStep();
		UI.MapFx.ShakeY = 0;
		UI.MapFx.Numbers.Reset();
		if (UI.MapFx.Paint == -2) UI.MapFx = FMapFxUI();
		if (Tick() != ToggleTick)
		{
			Toggle ^= 1;
			if (BackStage == 0x17) BackAt = (BackAt + BackSpeed) % 192;
			else if (BackStage == 9 || BackStage == 0x18 || BackStage == 0x19 || BackStage > 0x1b) Wave = (Wave + 1) % 16;
			ToggleTick = Tick();
		}
		if (FieldCursorPhase >= 0) RangePhase = FieldCursorPhase;
		else if (Tick() - RangeTick > 2)
		{
			RangePhase = (RangePhase + 1) % 20;
			RangeTick = Tick();
		}
	}

	void FGame::ResetPhases()
	{
		Toggle = FrameA = FrameB = RangePhase = Water = Shiver = 0;
		ToggleTick = FrameTick = RangeTick = WaterTick = ShiverTick = Tick();
	}

	void FGame::WaterStep()
	{
		if (Tick() - WaterTick > 1)
		{
			Water = (Water + 1) % 16;
			bWaterStill = false;
			WaterTick = Tick();
		}
	}

	void FGame::Redraw(int32 Mode)
	{
		if (Trail >= 0) Map[Trail] = 0;
		Trail = CursorMode == 6 ? 4 + (CurY * MapW + CurX) * 4 + 3 : -1;
		if (Mode == 0) WaterStep();
		MapFrame(true, true);
	}

	void FGame::Music(int32 Id, int32 Mode)
	{
		if (LastMusic == Id && Id >= 0) return;   // a second -1 begins the fade-out anew (the original compares its byte with the whole number)
		LastMusic = Id;
		UI.MusicId = Id;
		Host.OnMusic(Id, Mode);
		Touch();
	}

	void FGame::Sfx(int32 Bank, int32 Id, bool bSecond, int32 Loops)
	{
		if (!SfxOn || bSkipTalk || DuelBg || Id < -1 || Bank < 0) return;   // -1: what plays on this handle stops
		const int32 Entry = Bank >= 0x10 ? Bank : (Bank <= 1 ? 0x1f : 0x50);
		UE_LOG(LogTemp, Verbose, TEXT("FD2Fx sound %d %d"), Entry, Id);
		Host.OnSfx(Entry, Id, Bank == 1 || bSecond ? 1 : 0, Loops);
	}

	void FGame::FadeOut()
	{
		for (int32 I = 1; I <= 16; ++I) { Shade(I * 4 / 63.f); Delay(8); }
		Shade(1.f);
		Touch();
	}

	void FGame::FadeIn()
	{
		for (int32 I = 16; I > 0; --I) { Shade(I * 4 / 63.f); Delay(8); }
		Shade(0.f);
		Delay(2);
	}

	void FGame::Light(int32 V)
	{
		// this much is added to every colour of the palette, 63 makes everything white
		Shade(-FMath::Min(V, 63) / 63.f);
		Touch();
	}

	void FGame::Darken(int32 V)
	{
		Shade(FMath::Min(V, 63) / 63.f);
		Touch();
	}

	FCell FGame::CellInfo(int32 X, int32 Y)
	{
		FCell C;
		if (X < 0 || Y < 0 || X >= MapW || Y >= MapH) return C;
		const uint8* P = Cell(X, Y);
		C.Tile = (uint16)((P[0] | (P[1] << 8)) & 0x3ff);
		C.Index = P[2] & 0x1f;
		const int32 A = C.Tile * 4;
		if (A + 3 < TileAttr.Num())
		{
			C.Attr0 = TileAttr[A];
			C.Terrain = TileAttr[A + 1];
			C.Attr2 = TileAttr[A + 2];
			C.Attr3 = TileAttr[A + 3];
		}
		return C;
	}

	// ------------------------------------------------------------------ text
	FString FGame::ResolveTokens(const FString& In) const
	{
		FString R = In;
		if (R.Contains(TEXT("{")))
		{
			R = R.Replace(TEXT("{A1}"), *SysText(TextArg1));
			R = R.Replace(TEXT("{A2}"), *SysText(TextArg2));
			R = Particles(R.Replace(TEXT("{N}"), *FString::FromInt(TextNum).Replace(TEXT("-"), TEXT("　"))));   // the original has no picture for a minus: an empty cell
		}
		return R;
	}

	void FGame::SpeakerFor(int16 Code, int32 Arg, int32& OutPortrait, int32& OutBox, FString& OutSpeaker, int32& OutFocus)
	{
		OutBox = (Code == TC_PortraitTopById || Code == TC_PortraitTopByUnit) ? 0 : 1;
		OutFocus = -1;
		if (Code == TC_PortraitTopById || Code == TC_PortraitBottomById)
		{
			OutFocus = FindUnitById(Arg);
			const FUnit* Found = nullptr;
			if (LastFound >= 1000) Found = &RosterUnits[LastFound - 1000];
			else if (LastFound >= 0) Found = &U[LastFound];
			OutPortrait = (Arg == 0x27 || !Found) ? Arg : Found->Type;
			OutSpeaker = Found ? UnitName(*Found) : SysText(Arg + 1);
		}
		else
		{
			const int32 I = FMath::Clamp(Arg, 0, MaxUnits - 1);
			OutFocus = I;
			OutPortrait = U[I].Type;
			OutSpeaker = UnitName(U[I]);
		}
	}

	// ------------------------------------------------------------------ map & pathfinding
	void FGame::ClearOverlay()
	{
		Trail = -1;
		const int32 N = (Map.Num() >= 4) ? (Map[0] * Map[2]) : 0;
		for (int32 I = 0; I < N; ++I)
		{
			uint8* P = &Map[4 + I * 4];
			P[3] = 0xff;
			P[2] &= 0x1f;
			P[1] &= 0x03;
		}
	}

	struct FRangeCtx { FGame* G; const uint8* Cost; };

	static bool RangeTry(FRangeCtx& C, int32 NX, int32 NY, uint8 R, uint8& OutR)
	{
		uint8* P = C.G->Cell(NX, NY);
		const int32 Tile = (P[0] | (P[1] << 8)) & 0x3ff;
		const uint8 Terr = (Tile * 4 + 1 < C.G->TileAttr.Num()) ? C.G->TileAttr[Tile * 4 + 1] : 0;
		const uint8 Cst = C.Cost[Terr];
		if (R < Cst) return false;
		int8 NR = (int8)(uint8)(R - Cst);
		if (NR <= (int8)P[3]) return false;
		if (P[2] & 0x40) return false;
		if (P[2] & 0x80) NR = 0;
		P[3] = (uint8)NR;
		OutR = (uint8)NR;
		return true;
	}

	static void RangeDfs(FRangeCtx& C, int32 X, int32 Y, uint8 R)
	{
		uint8 NR;
		if (X + 1 < C.G->MapW && RangeTry(C, X + 1, Y, R, NR)) RangeDfs(C, X + 1, Y, NR);
		if (X > 0 && RangeTry(C, X - 1, Y, R, NR)) RangeDfs(C, X - 1, Y, NR);
		if (Y + 1 < C.G->MapH && RangeTry(C, X, Y + 1, R, NR)) RangeDfs(C, X, Y + 1, NR);
		if (Y > 0 && RangeTry(C, X, Y - 1, R, NR)) RangeDfs(C, X, Y - 1, NR);
	}

	void FGame::RangeFill(const uint8* Cost, int32 X, int32 Y, int32 Mv)
	{
		if (!Cost || X < 0 || Y < 0 || X >= MapW || Y >= MapH) return;
		Cell(X, Y)[3] = (uint8)Mv;
		FRangeCtx C{ this, Cost };
		RangeDfs(C, X, Y, (uint8)Mv);
	}

	struct FPathCtx
	{
		FGame* G;
		const uint8* Cost;
		uint8* Out;
		int32 TX, TY, Mode;
		int32 Depth = 0;
		int32 Best = 0xff;
		struct FFrame { int32 X, Y; uint8 R; uint8 Dir; };
		TArray<FFrame> Stack;
	};

	static int32 PathTurns(FPathCtx& C)
	{
		int32 Runs = 0;
		int32 Prev = 0xff;
		for (int32 I = 0; I < C.Depth; ++I)
		{
			if (C.Stack[I].Dir != Prev) { ++Runs; Prev = C.Stack[I].Dir; }
		}
		return (Runs << 2) & 0xff;
	}

	static void PathCheckTarget(FPathCtx& C, int32 X, int32 Y)
	{
		if (X != C.TX || Y != C.TY) return;
		if (C.Depth > C.Best) return;
		C.Best = C.Depth;
		if (C.Depth == 0) return;
		for (int32 I = 0; I < C.Depth; ++I) C.Out[I] = C.Stack[I].Dir;
	}

	static void PathDfs(FPathCtx& C, int32 X, int32 Y, uint8 R);

	static bool PathTry(FPathCtx& C, int32 NX, int32 NY, uint8 R, uint8& OutR)
	{
		uint8* P = C.G->Cell(NX, NY);
		const int32 Tile = (P[0] | (P[1] << 8)) & 0x3ff;
		const uint8 Terr = (Tile * 4 + 1 < C.G->TileAttr.Num()) ? C.G->TileAttr[Tile * 4 + 1] : 0;
		const uint8 Cst = C.Cost[Terr];
		if (R < Cst) return false;
		int8 NR = (int8)(uint8)(R - Cst);
		const int8 Cur = (int8)P[3];
		uint8 T;
		if (NR < Cur) return false;
		if (NR > Cur)
		{
			T = (uint8)PathTurns(C);
		}
		else
		{
			if (C.Mode != 1) return false;
			T = (uint8)PathTurns(C);
			if (T <= (P[1] & 0xfc)) return false;
		}
		P[1] = (uint8)((T & 0xfc) | (P[1] & 0x03));
		if (C.Mode == 2)
		{
			P[3] = (uint8)NR;
			if (P[2] & 0x40)
			{
				C.Out[0] = (uint8)NX;
				C.Out[1] = (uint8)NY;
				C.Best = 1;
			}
			OutR = (uint8)NR;
			return true;
		}
		if (P[2] & 0x40) return false;
		if (P[2] & 0x80) NR = 0;
		P[3] = (uint8)NR;
		PathCheckTarget(C, NX, NY);
		OutR = (uint8)NR;
		return true;
	}

	static void PathDfs(FPathCtx& C, int32 X, int32 Y, uint8 R)
	{
		if (C.Stack.Num() <= C.Depth) C.Stack.SetNum(C.Depth + 1);
		C.Stack[C.Depth] = { X, Y, R, 3 };
		++C.Depth;
		const int32 Me = C.Depth - 1;
		uint8 NR;
		C.Stack[Me].Dir = 3;
		if (X + 1 < C.G->MapW && PathTry(C, X + 1, Y, R, NR)) PathDfs(C, X + 1, Y, NR);
		C.Stack[Me].Dir = 1;
		if (X > 0 && PathTry(C, X - 1, Y, R, NR)) PathDfs(C, X - 1, Y, NR);
		C.Stack[Me].Dir = 0;
		if (Y + 1 < C.G->MapH && PathTry(C, X, Y + 1, R, NR)) PathDfs(C, X, Y + 1, NR);
		C.Stack[Me].Dir = 2;
		if (Y > 0 && PathTry(C, X, Y - 1, R, NR)) PathDfs(C, X, Y - 1, NR);
		--C.Depth;
	}

	int32 FGame::FindPath(const uint8* Cost, int32 X, int32 Y, int32 Mv, uint8* Out, int32 TX, int32 TY, int32 Mode)
	{
		if (!Cost || X < 0 || Y < 0 || X >= MapW || Y >= MapH) return 0xff;
		Cell(X, Y)[3] = (uint8)Mv;
		FPathCtx C;
		C.G = this;
		C.Cost = Cost;
		C.Out = Out;
		C.TX = TX;
		C.TY = TY;
		C.Mode = Mode;
		C.Depth = 0;
		C.Best = 0xff;
		PathCheckTarget(C, X, Y);
		PathDfs(C, X, Y, (uint8)Mv);
		return C.Best;
	}

	void FGame::MarkBlockers(int32 Side)
	{
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if (W.Flags & UF_Gone) continue;
			const bool bOther = (Side == 0 && W.Side != 0) || (Side != 0 && W.Side == 0);
			if (!bOther) continue;
			const int32 X = W.X, Y = W.Y;
			if (X != 0) Cell(X - 1, Y)[2] |= 0x80;
			if (Y != 0) Cell(X, Y - 1)[2] |= 0x80;
			if (X < MapW - 1) Cell(X + 1, Y)[2] |= 0x80;
			if (Y < MapH - 1) Cell(X, Y + 1)[2] |= 0x80;
			Cell(X, Y)[2] |= 0x40;
		}
	}

	void FGame::ClearOverlayAtUnits(int32 Except, int32 Side)
	{
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if (I == Except || (W.Flags & UF_Gone)) continue;
			const bool bOwn = (Side == 0) ? (W.Side == 0) : (W.Side != 0);
			if (bOwn) Cell(W.X, W.Y)[3] = 0xff;
		}
	}

	static bool SideMatch(int32 Want, uint8 Side)
	{
		return (Want == 0 && Side == 0) || (Want == 1 && Side != 0) || (Want == 2 && Side == 1) || (Want == 3 && Side == 2);
	}

	int32 FGame::CountNear(int32 X, int32 Y, int32 Dist, uint8* Out, int32 Side)
	{
		int32 N = 0;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if ((W.Flags & 1) == 0 && FMath::Abs(W.X - X) + FMath::Abs(W.Y - Y) < Dist && SideMatch(Side, W.Side))
			{
				if (Out) Out[N] = (uint8)I;
				++N;
			}
		}
		return N;
	}

	int32 FGame::RangeTargets(int32 X, int32 Y, uint8* Out, int32 Range, int32 MinRange, int32 Side)
	{
		if (Range < 0x10)
		{
			RangeFill(Data.TerrainCost(0), X, Y, Range);
			if (MinRange != 0)
			{
				for (int32 YY = 0; YY < MapH; ++YY)
				{
					for (int32 XX = 0; XX < MapW; ++XX)
					{
						if (FMath::Abs(XX - X) + FMath::Abs(YY - Y) < MinRange) Cell(XX, YY)[3] = 0xff;
					}
				}
			}
		}
		else
		{
			for (int32 XX = 0; XX < MapW; ++XX) if (FMath::Abs(XX - X) <= Range - 0x10) Cell(XX, Y)[3] = 0;
			for (int32 YY = 0; YY < MapH; ++YY) if (FMath::Abs(YY - Y) <= Range - 0x10) Cell(X, YY)[3] = 0;
		}
		int32 N = 0;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if ((W.Flags & 1) == 0 && Cell(W.X, W.Y)[3] != 0xff && SideMatch(Side, W.Side))
			{
				if (Out) Out[N] = (uint8)I;
				++N;
			}
		}
		return N;
	}

	int32 FGame::LineTargets(int32 X, int32 Y, uint8* Out, int32 FromX, int32 FromY, int32 Len, int32 Side)
	{
		int32 DX = 0, DY = 0, N = 0;
		if (FromX == X) DY = (Y < FromY) ? -1 : 1;
		else DX = (X < FromX) ? -1 : 1;
		const int32 SX = CurX, SY = CurY;
		CurX = FromX;
		CurY = FromY;
		for (int32 K = 0; K < Len; ++K)
		{
			CurX += DX;
			CurY += DY;
			if (CurX < MapW && CurX >= 0 && CurY < MapH && CurY >= 0)
			{
				const int32 T = UnitAtCursor();
				if (T != -1 && ((Side == 0 && U[T].Side != 0) || (Side != 0 && U[T].Side == 0)))
				{
					Out[N++] = (uint8)T;
				}
			}
		}
		CurX = SX;
		CurY = SY;
		return N;
	}

	int32 FGame::CollectReachable(TArray<uint8>& Out)
	{
		Out.Reset();
		for (int32 Y = 0; Y < MapH; ++Y)
		{
			for (int32 X = 0; X < MapW; ++X)
			{
				if (Cell(X, Y)[3] != 0xff) { Out.Add((uint8)X); Out.Add((uint8)Y); }
			}
		}
		return Out.Num() / 2;
	}

	// ------------------------------------------------------------------ cursor
	void FGame::CursorUp()
	{
		if (CurY != 0)
		{
			if (CurSY < 2 && ScrollY != 0) { --CurY; --ScrollY; }
			else { --CurY; --CurSY; if (CursorMode == 0) return; }
		}
		Redraw(0);
	}

	void FGame::CursorDown()
	{
		if (MapH - 1 != CurY)
		{
			if (CurSY < 6 || MapH - 8 == ScrollY) { ++CurY; ++CurSY; if (CursorMode == 0) return; }
			else { ++CurY; ++ScrollY; }
		}
		Redraw(0);
	}

	void FGame::CursorRight()
	{
		if (MapW - 1 != CurX)
		{
			if (CurSX < 0xb || MapW - 0xd == ScrollX) { ++CurX; ++CurSX; if (CursorMode == 0) return; }
			else { ++CurX; ++ScrollX; }
		}
		Redraw(0);
	}

	void FGame::CursorLeft()
	{
		if (CurX != 0)
		{
			if (CurSX < 2 && ScrollX != 0) { --CurX; --ScrollX; }
			else { --CurX; --CurSX; if (CursorMode == 0) return; }
		}
		Redraw(0);
	}

	void FGame::CursorTo(int32 X, int32 Y)
	{
		Redraw(0);
		int32 Guard = 0;
		while (X != CurX && Guard++ < 256)
		{
			const int32 From = ScrollX;
			if (X < CurX) CursorLeft(); else CursorRight();
			if (CursorMode != 0 && CursorMode != 6) WaitTick(1);
			else if (CursorMode != 0 || From != ScrollX) WaitSkippable(DrawTime);
			FlushKeys();
		}
		Guard = 0;
		while (Y != CurY && Guard++ < 256)
		{
			const int32 From = ScrollY;
			if (Y < CurY) CursorUp(); else CursorDown();
			if (CursorMode != 0 && CursorMode != 6) WaitTick(1);
			else if (CursorMode != 0 || From != ScrollY) WaitSkippable(DrawTime);
			FlushKeys();
		}
		Touch();
	}

	void FGame::ScrollTo(int32 X, int32 Y)
	{
		CursorMode = 0;
		int32 Guard = 0;
		while (X != ScrollX && Guard++ < 256)
		{
			if (X < ScrollX) { --CurX; --ScrollX; } else { ++CurX; ++ScrollX; }
			Redraw(0);
			WaitSkippable(DrawTime);
			FlushKeys();
		}
		Guard = 0;
		while (Y != ScrollY && Guard++ < 256)
		{
			if (Y < ScrollY) { --CurY; --ScrollY; } else { ++CurY; ++ScrollY; }
			Redraw(0);
			WaitSkippable(DrawTime);
			FlushKeys();
		}
	}

	int32 FGame::UnitAtCursor()
	{
		for (int32 I = 0; I < NU; ++I)
		{
			if (U[I].X == CurX && U[I].Y == CurY && !IsGone(I)) return I;
		}
		return -1;
	}

	int32 FGame::FindUnitById(int32 Id)
	{
		LastFound = -1;
		for (int32 I = 0; I < NU; ++I)
		{
			if (U[I].Id == Id)
			{
				LastFound = I;
				if (!IsGone(I)) return I;
			}
		}
		if (LastFound < 0)
		{
			for (int32 R = 0; R < NumRoster; ++R)
			{
				if (RosterUnits[R].Id == Id) LastFound = 1000 + R;
			}
		}
		return -1;
	}

	void FGame::ApplyOpenedChests()
	{
		for (int32 Y = 0; Y < MapH; ++Y)
		{
			for (int32 X = 0; X < MapW; ++X)
			{
				const FCell C = CellInfo(X, Y);
				if ((C.Attr0 & 0x60) == 0x20 && Flags32[C.Index & 0x1f] != 0)
				{
					uint8* P = Cell(X, Y);
					const uint16 T = (uint16)((P[0] | (P[1] << 8)) + 1);
					P[0] = (uint8)T;
					P[1] = (uint8)(T >> 8);
					P[2] = 0;
				}
			}
		}
	}

	int32 FGame::FindChestTile(int32 Index, int32& OX, int32& OY)
	{
		for (int32 Y = 0; Y < MapH; ++Y)
		{
			for (int32 X = 0; X < MapW; ++X)
			{
				const FCell C = CellInfo(X, Y);
				if ((C.Attr0 & 0x60) == 0x20 && C.Index == Index) { OX = X; OY = Y; return 0; }
			}
		}
		return -1;
	}

	// ------------------------------------------------------------------ unit movement
	void FGame::StepSound(int32 I)
	{
		static const uint8 Every[] = { 6, 4, 9, 6 }, Sample[] = { 9, 9, 11, 10 };
		// class 0: a script that moves somebody who has not come yet; there the original reads a zero in front of its table
		const int32 K = IsFlying(I) ? 3 : U[I].Class == 0 ? 0 : FMath::Min<int32>(Data.Exe.U8(0x442725 + U[I].Class - 1), 2);
		if (StepCount++ % Every[K] == 0) Sfx(0, Sample[K]);
	}

	void FGame::StepUnit(int32 I, int32 Dir)
	{
		FUnit& W = U[I];
		W.Dir = (uint8)Dir;
		bool bScroll = false;
		switch (Dir)
		{
		case Dir_Down:
			if ((int32)W.Y - ScrollY < 6 || MapH - ViewH == ScrollY) ++CurSY; else bScroll = true;
			break;
		case Dir_Left:
			if ((int32)W.X - ScrollX < 2 && ScrollX != 0) bScroll = true; else --CurSX;
			break;
		case Dir_Up:
			if ((int32)W.Y - ScrollY < 2 && ScrollY != 0) bScroll = true; else --CurSY;
			break;
		default:
			if ((int32)W.X - ScrollX < 0xb || MapW - ViewW == ScrollX) ++CurSX; else bScroll = true;
			break;
		}
		bWalkScroll = bScroll;
		for (int32 F = 1; F < 7; ++F)
		{
			StepSound(I);
			W.Step = (uint8)F;
			WalkX = (Dir == Dir_Right ? 4 : Dir == Dir_Left ? -4 : 0) * F;
			WalkY = (Dir == Dir_Down ? 4 : Dir == Dir_Up ? -4 : 0) * F;
			if (FadeWalk && FadeWalk != 0x40) { ++FadeWalk; Shade(FMath::Min(1.f, FadeWalk / 63.f)); }
			WaterStep();
			MapFrame(false, false);                          // neither the cursor nor what it says about the ground while someone walks
			WaitSkippable((int32)(Clock + 1e-6) == WalkTick ? ToTick(1) : DrawTime);
			WalkTick = (int32)(Clock + 1e-6);
		}
		switch (Dir)
		{
		case Dir_Down: ++W.Y; ++CurY; if (bScroll) ++ScrollY; break;
		case Dir_Left: --W.X; --CurX; if (bScroll) --ScrollX; break;
		case Dir_Up: --W.Y; --CurY; if (bScroll) --ScrollY; break;
		default: ++W.X; ++CurX; if (bScroll) ++ScrollX; break;
		}
		W.Step = 0;
		WalkX = WalkY = 0;
		Touch();
		CheckEventTile(CurX, CurY, 0);
	}

	void FGame::WalkDirs(int32 I, const uint8* Dirs, int32 N)
	{
		for (int32 K = 0; K < N; ++K) StepUnit(I, Dirs[K]);
	}

	void FGame::ResetFacing()
	{
		for (int32 I = 0; I < NU; ++I) U[I].Dir = 0;
		Delay(20);
	}

	void FGame::ClearActed()
	{
		for (int32 I = 0; I < NU; ++I) U[I].Flags &= 0x7f;
	}

	void FGame::CheckAllActed()
	{
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if ((W.Flags & 0x81) == 0 && W.Side == 2 && W.Status[4] == 0) return;
		}
		PanelEnabled = 0;
		CursorMode = 0;
		EndPlayerPhase();
		CursorMode = 1;
		PanelEnabled = 1;
	}

	void FGame::WalkScript(int32 Index)
	{
		const uint8* P = Data.WalkScript(Index);
		if (!P) return;
		const int32 Count = *P++;
		uint8 Units[32] = {}, Dirs[32] = {};
		for (int32 E = 0; E < Count; ++E)
		{
			const uint8 Steps = P[0];
			const int32 N = P[1];
			for (int32 K = 0; K < N && K < 32; ++K) { Units[K] = P[2 + K * 2]; Dirs[K] = P[3 + K * 2]; }
			P += 2 + N * 2;
			if ((Steps & 0x80) == 0)
			{
				for (int32 S = 0; S < Steps; ++S)
				{
					for (int32 F = 1; F < 7; ++F)
					{
						StepSound(Units[0]);
						for (int32 K = 0; K < N; ++K) { U[Units[K]].Dir = Dirs[K]; U[Units[K]].Step = (uint8)F; }
						const bool bFades = FadeWalk != 0 && FadeWalk != 0x40;
						if (bFades) { ++FadeWalk; Shade(FMath::Min(1.f, FadeWalk / 63.f)); }
						Redraw(bFades);
						WaitTick(1);
						FlushKeys();
					}
					for (int32 K = 0; K < N; ++K)
					{
						FUnit& W = U[Units[K]];
						switch (Dirs[K])
						{
						case Dir_Down: ++W.Y; break;
						case Dir_Left: --W.X; break;
						case Dir_Right: ++W.X; break;
						default: --W.Y; break;
						}
						W.Step = 0;
					}
				}
			}
			else
			{
				const int32 Pause = Steps & 0x7f;
				if (Pause == 0) WaitTick(1);
				for (int32 K = 0; K < N; ++K) U[Units[K]].Dir = Dirs[K];
				if (Pause == 0)
				{
					// a hop: the listed units stand higher for two ticks
					UI.MapFx.Hopping = TArray<uint8>(Units, N);
					GroundStep();
					UI.Cursor = 0;
					UI.Panel.Items.Reset();
					WaitTick(2);
					UI.MapFx.Hopping.Reset();
					Redraw(0);
					FlushKeys();
				}
				else
				{
					for (int32 F = 0; F < Pause; ++F) { Redraw(0); WaitTick(1); FlushKeys(); }
				}
			}
		}
		Redraw(1);
	}

	void FGame::CheckEventTile(int32 X, int32 Y, int32 Phase)
	{
		const FCell C = CellInfo(X, Y);
		if ((C.Attr0 & 0x60) == 0 && C.Index != 0)
		{
			const int32 O = 0x33 + (C.Index - 1) * 2;
			const int32 Ev = State[O];
			if (Ev != 0xff && State[O + 1] == Phase) PendingEvent = Ev;
		}
	}

	void FGame::FaceTowards(int32 A, int32 B)
	{
		FUnit& P = U[A];
		const FUnit& Q = U[B];
		const int32 DX = FMath::Abs((int32)P.X - Q.X);
		const int32 DY = FMath::Abs((int32)P.Y - Q.Y);
		if (DX <= DY) P.Dir = (Q.Y < P.Y) ? 2 : 0;
		else P.Dir = (Q.X < P.X) ? 1 : 3;
	}

	bool FGame::IsFlying(int32 I)
	{
		const FUnit& W = U[I];
		return W.Type != 0x1c && (W.Class == 0x13 || W.Race == 4 || W.Race == 5);
	}

	int32 FGame::MoveClass(int32 I)
	{
		const FUnit& W = U[I];
		int32 C = W.Class;
		if (IsFlying(I)) C = 0x13;
		if (W.Id == 0x1c) C = 1;
		return C;
	}

	// ------------------------------------------------------------------ items & stats
	void FGame::RecalcStats(int32 I)
	{
		FUnit& W = U[I];
		int32 AP = W.APBase, DP = W.DPBase;
		int32 Ev = W.DXBase;
		if (W.Status[2] != 0) Ev += 15;
		int32 Hit = Ev;
		for (int32 S = 0; S < 8; ++S)
		{
			if (W.Slot[S].Flag & Slot_Equipped)
			{
				const uint8* It = Data.Item(W.Slot[S].Item);
				if (!It) continue;
				AP += (int16)(It[1] | (It[2] << 8));
				DP += (int16)(It[5] | (It[6] << 8));
				Hit += (int16)(It[3] | (It[4] << 8));
				Ev += (int16)(It[7] | (It[8] << 8));
			}
		}
		const double Mul = Data.Exe.F64(0x44018d); // 1.15
		if (W.Status[0] != 0) AP = (int32)(AP * Mul);
		if (W.Status[1] != 0) DP = (int32)(DP * Mul);
		W.AP = (int16)AP;
		W.DP = (int16)DP;
		W.HIT = (int16)Hit;
		W.EV = (int16)Ev;
	}

	void FGame::RecalcRoster(int32 R)
	{
		FUnit& W = RosterUnits[R];
		int32 AP = W.APBase, DP = W.DPBase, Hit = W.DXBase, Ev = W.DXBase;
		for (int32 S = 0; S < 8; ++S)
		{
			if (W.Slot[S].Flag & Slot_Equipped)
			{
				const uint8* It = Data.Item(W.Slot[S].Item);
				if (!It) continue;
				AP += (int16)(It[1] | (It[2] << 8));
				DP += (int16)(It[5] | (It[6] << 8));
				Hit += (int16)(It[3] | (It[4] << 8));
				Ev += (int16)(It[7] | (It[8] << 8));
			}
		}
		W.AP = (int16)AP;
		W.DP = (int16)DP;
		W.HIT = (int16)Hit;
		W.EV = (int16)Ev;
	}

	int32 FGame::FindEquipped(int32 I, int32 Armor)
	{
		for (int32 S = 0; S < 8; ++S)
		{
			const auto& Sl = U[I].Slot[S];
			if ((Sl.Flag & Slot_Equipped) && ((Armor == 0 && Sl.Item < 0x80) || (Armor != 0 && Sl.Item > 0x7f))) return S;
		}
		return -1;
	}

	int32 FGame::CountItems(int32 I)
	{
		int32 N = 0;
		for (int32 S = 0; S < 8; ++S) if ((U[I].Slot[S].Flag & Slot_Empty) == 0) ++N;
		return N;
	}

	void FGame::RemoveItem(int32 I, int32 S)
	{
		FUnit& W = U[I];
		for (int32 K = S; K < 7; ++K) W.Slot[K] = W.Slot[K + 1];
		W.Slot[7].Flag = Slot_Empty;
	}

	int32 FGame::AddItem(int32 I, int32 Item)
	{
		for (int32 S = 0; S < 8; ++S)
		{
			if (U[I].Slot[S].Flag & Slot_Empty)
			{
				U[I].Slot[S].Flag = 0;
				U[I].Slot[S].Item = (uint8)Item;
				return 1;
			}
		}
		return -1;
	}

	void FGame::EquipSlot(int32 I, int32 S)
	{
		FUnit& W = U[I];
		const uint8 It = W.Slot[S].Item;
		for (int32 K = 0; K < 8; ++K)
		{
			if ((W.Slot[K].Flag & Slot_Equipped) && ((It < 0x80 && W.Slot[K].Item < 0x80) || (It > 0x7f && W.Slot[K].Item > 0x7f)))
			{
				W.Slot[K].Flag = 0;
			}
		}
		W.Slot[S].Flag = Slot_Equipped;
	}

	bool FGame::CanEquip(int32 I, int32 Item)
	{
		const uint8* Allowed = Data.ClassEquip(U[I].Class);
		const uint8* It = Data.Item(Item);
		if (!Allowed || !It) return false;
		for (int32 K = 0; K < 6; ++K) if (It[0] == Allowed[K]) return true;
		return false;
	}

	void FGame::GiveToAnyPlayer(int32 Item)
	{
		for (int32 I = 0; I < NU; ++I)
		{
			if (U[I].Side == 2 && AddItem(I, Item) != -1) return;
		}
	}

	int32 FGame::SpellList(int32 I, uint8* Out)
	{
		int32 N = 0;
		for (int32 B = 0; B < 5; ++B)
		{
			const uint8 V = U[I].Spells[B];
			for (int32 K = 0; K < 8; ++K)
			{
				if ((V >> K) & 1)
				{
					if (Out) Out[N] = (uint8)(B * 8 + K);
					++N;
				}
			}
		}
		return N;
	}

	void FGame::LearnSpell(int32 I, int32 Spell)
	{
		U[I].Spells[Spell / 8] |= (uint8)(1 << (Spell % 8));
	}

	int32 FGame::FindItemSlot(int32 I, int32 Item)
	{
		const int32 N = CountItems(I);
		for (int32 S = 0; S < N; ++S) if (SlotItem(I, S) == Item) return S;
		return -1;
	}

	int32 FGame::CountSide(int32 Side)
	{
		int32 N = 0;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if (W.Side == Side && W.Type != 0x79 && W.Race != 10 && !IsGone(I)) ++N;
		}
		return N;
	}

	bool FGame::RosterHas(int32 Id)
	{
		for (int32 R = 0; R < NumRoster; ++R) if (RosterUnits[R].Id == Id) return true;
		return false;
	}

	int32 FGame::AnyoneHasItem(int32 Item)
	{
		for (int32 I = 0; I < 0x10; ++I) if (FindItemSlot(I, Item) != -1) return 1;
		return -1;
	}

	void FGame::SetAI(int32 From, int32 To, int32 Mode)
	{
		for (int32 I = From; I <= To; ++I) U[I].AI = (uint8)((U[I].AI & 0xf0) | Mode);
	}

	void FGame::KillFrom(int32 From)
	{
		for (int32 I = From; I < NU; ++I) U[I].HP = 0;
		DeathCheck();
	}

	void FGame::HealRosterFull()
	{
		for (int32 R = 0; R < NumRoster; ++R)
		{
			RosterUnits[R].Flags = 0;
			RosterUnits[R].HP = RosterUnits[R].HPMax;
			RosterUnits[R].MP = RosterUnits[R].MPMax;
		}
	}

	// ------------------------------------------------------------------ stage setup
	void FGame::LoadStageFiles(int32 S)
	{
		Map = Data.Field.Entry(S * 3);
		MapEntry = S * 3;
		BackStage = Stage;
		BackAt = BackSpeed = 1;
		if (Map.Num() >= 4)
		{
			MapW = (int16)(Map[0] | (Map[1] << 8));
			MapH = (int16)(Map[2] | (Map[3] << 8));
		}
		ClearOverlay();
	}

	void FGame::InitStage(int32 S)
	{
		TextBank = S + 1;
		Placements = Data.Field.Entry(S * 3 + 2);
		const TArray<uint8> St = Data.Field.Entry(S * 3 + 1);
		FMemory::Memzero(State, sizeof(State));
		FMemory::Memcpy(State, St.GetData(), FMath::Min(St.Num(), (int32)StateSize));
		bHaveState = true;
		LoadStageFiles(S);
		TileSet = State[0];
		TileAttr = Data.Shape.Entry(TileSet * 2 + 1);
		NumPartySlots = State[1];
		NumEnemyRoster = State[2];
		NU = NumPartySlots;
		U = BattleUnits;      // behind the last one stay those of the chapter before, as in the original: some scenes move people who have not come
		int32 Used = 0;
		int32 R = 0;
		for (int32 I = 0; I < NumPartySlots; ++I)
		{
			FUnit& W = BattleUnits[I];
			const bool bReserved = S < 0xd && I == 6 && (R >= NumRoster || RosterUnits[R].Id != 2);
			if (bReserved || Used >= NumRoster)
			{
				FMemory::Memzero(&W, sizeof(W));
				W.Flags = 1;
				continue;
			}
			W = RosterUnits[R++];
			const int32 PO = 2 + (NumEnemyRoster + Used) * 6;
			if (PO + 2 < Placements.Num())
			{
				W.X = Placements[PO];
				W.Y = Placements[PO + 2];
			}
			W.Sprite = 0;
			W.Dir = 0;
			W.Step = 0;
			W.Side = 2;
			W.DropType = 0xff;
			FMemory::Memzero(W.Status, 6);
			RecalcStats(I);
			++Used;
		}
		SpawnGroup(0);
	}

	void FGame::SpawnGroup(int32 Group)
	{
		Placements = Data.Field.Entry(Stage * 3 + 2);
		for (int32 R = 0; R < NumEnemyRoster; ++R)
		{
			if (State[0x98 + R * 0x1a] == Group) CreateEnemy(R);
		}
		Touch();
	}

	void FGame::CreateEnemy(int32 R)
	{
		if (NU >= MaxUnits) return;
		FUnit& W = BattleUnits[NU];
		FMemory::Memzero(&W, sizeof(W));
		const int32 PO = 2 + R * 6;
		int32 PX = PO + 2 < Placements.Num() ? Placements[PO] : 0;
		int32 PY = PO + 2 < Placements.Num() ? Placements[PO + 2] : 0;
		int32 BX = PX, BY = PY;
		MarkBlockers(0);
		MarkBlockers(1);
		if (ExactSpawn == 0)
		{
			int32 Best = 0xff;
			for (int32 Y = 0; Y < MapH; ++Y)
			{
				for (int32 X = 0; X < MapW; ++X)
				{
					if ((Cell(X, Y)[2] & 0x40) == 0)
					{
						const int32 D = FMath::Abs(X - PX) + FMath::Abs(Y - PY);
						if (D <= Best) { Best = D; BX = X; BY = Y; }
					}
				}
			}
		}
		ClearOverlay();
		const uint8* E = &State[0x83 + R * 0x1a];
		const uint8 Type = E[1];
		const uint8 Lvl = E[4];
		int32 HP, MP;
		if (Type < 0x44)
		{
			const uint8* B = Data.CharBase(Type);
			const uint8* G = Data.Growth(Type);
			HP = (int16)(B[3] | (B[4] << 8)) + G[6] * (Lvl - 1);
			MP = (int16)(B[5] | (B[6] << 8)) + (Lvl - 1) * G[8];
			W.Race = B[0];
			W.Class = B[1];
			W.APBase = (int16)(G[0] * Lvl + (int16)(B[0x12] | (B[0x13] << 8)));
			W.DPBase = (int16)(G[2] * Lvl + (int16)(B[0x14] | (B[0x15] << 8)));
			W.MV = B[7];
			W.DXBase = (int16)(G[4] * Lvl + (int16)(B[0x16] | (B[0x17] << 8)));
		}
		else
		{
			const uint8* M = Data.Monster(Type - 0x44);
			HP = Lvl * (int16)(M[2] | (M[3] << 8));
			MP = Lvl * M[4];
			W.Race = M[0];
			W.Class = M[1];
			W.APBase = (int16)(Lvl * M[5]);
			W.DPBase = (int16)(Lvl * M[6]);
			W.DXBase = (int16)(Lvl * M[7]);
			W.MV = M[8];
		}
		W.X = (uint8)BX;
		W.Y = (uint8)BY;
		W.Side = E[0];
		W.Type = Type;
		W.Id = Type;
		if (E[5] == 0xff)
		{
			W.Slot[0] = { 0x40, E[6] };
			W.Slot[1] = { 0x80, 0 };
		}
		else
		{
			W.Slot[0] = { 0x40, E[5] };
			W.Slot[1] = { 0x40, E[6] };
		}
		for (int32 K = 0; K < 6; ++K)
		{
			W.Slot[2 + K].Flag = (E[7 + K] == 0xff) ? 0x80 : 0;
			W.Slot[2 + K].Item = E[7 + K];
		}
		FMemory::Memcpy(W.Spells, &E[0xd], 4);
		W.Spells[4] = 0;
		W.Level = Lvl;
		W.DropType = E[0x16];
		W.DropValue = (uint16)(E[0x17] | (E[0x18] << 8));
		W.AI = E[0x11];
		W.AIArg1 = E[0x12];
		W.AIArg2 = E[0x13];
		W.AIArg3 = E[2];
		W.Exp = (W.Side == 2) ? 0 : 0xff;
		W.HP = W.HPMax = (uint16)HP;
		W.MP = W.MPMax = (uint16)MP;
		RecalcStats(NU);
		++NU;
	}

	void FGame::JoinParty(int32 Type)
	{
		if (NumRoster >= MaxRoster) return;
		FUnit& W = RosterUnits[NumRoster];
		FMemory::Memzero(&W, sizeof(W));
		const uint8* B = Data.CharBase(Type);
		const uint8* G = Data.Growth(Type);
		const uint8 Lvl = B[2];
		W.Flags = 0;
		W.Side = 2;
		W.Type = (uint8)Type;
		W.Id = (uint8)Type;
		W.Slot[0] = { 0x40, B[0xc] };
		W.Slot[1] = { 0x40, B[0xd] };
		for (int32 K = 0; K < 4; ++K)
		{
			W.Slot[2 + K].Flag = (B[0xe + K] == 0xff) ? 0x80 : 0;
			W.Slot[2 + K].Item = B[0xe + K];
		}
		W.Slot[6].Flag = 0x80;
		W.Slot[7].Flag = 0x80;
		FMemory::Memcpy(W.Spells, &B[8], 4);
		W.Spells[4] = 0;
		W.Race = B[0];
		W.Class = B[1];
		W.Level = Lvl;
		W.DropType = 0xff;
		W.APBase = (int16)((int16)(B[0x12] | (B[0x13] << 8)) + G[0] * Lvl);
		W.DPBase = (int16)((int16)(B[0x14] | (B[0x15] << 8)) + G[2] * Lvl);
		W.MV = B[7];
		W.Exp = 0;
		W.DXBase = (int16)((int16)(B[0x16] | (B[0x17] << 8)) + G[4] * Lvl);
		W.HP = W.HPMax = (uint16)(G[6] * (Lvl - 1) + (int16)(B[3] | (B[4] << 8)));
		W.MP = W.MPMax = (uint16)((int16)(B[5] | (B[6] << 8)) + (Lvl - 1) * G[8]);
		RecalcRoster(NumRoster);
		++NumRoster;
	}

	void FGame::SyncRoster()
	{
		for (int32 I = 0; I < NU; ++I)
		{
			FUnit& B = BattleUnits[I];
			for (int32 R = 0; R < NumRoster; ++R)
			{
				FUnit& Ro = RosterUnits[R];
				if (B.Id != Ro.Id) continue;
				if (B.Id == 0 && (B.Flags & 1)) continue;
				Ro = B;
				FMemory::Memzero(Ro.Status, 6);
				Ro.Flags &= 1;
				if (Ro.Flags != 1) Ro.HP = Ro.HPMax;
				Ro.MP = Ro.MPMax;
				RecalcRoster(R);
			}
		}
	}

	void FGame::StartStage()
	{
		CursorMode = 0;
		Result = 0;
		InitStage(Stage);
		FMemory::Memzero(Flags32, sizeof(Flags32));
		ScrollX = ScrollY = CurX = CurY = CurSX = CurSY = 0;
		Redraw(1);
		CursorMode = 1;
		FadeIn();
		Turn = 1;
	}

	void FGame::SetupScene(const uint8* Xs, const uint8* Ys, const uint8* Dirs, int32 DirConst, int32 From, int32 To,
		int32 Extra, int32 EX, int32 EY, int32 EDir, int32 SX, int32 SY)
	{
		FadeOut();
		ClearActed();
		for (int32 I = From; I <= To; ++I)
		{
			U[I].X = Xs[I];
			U[I].Y = Ys[I];
			U[I].Dir = (uint8)(Dirs ? Dirs[I] : DirConst);
		}
		if (Extra != 0)
		{
			U[Extra].X = (uint8)EX;
			U[Extra].Y = (uint8)EY;
			U[Extra].Dir = (uint8)EDir;
		}
		CursorMode = 0;
		ScrollX = CurX = SX;
		ScrollY = CurY = SY;
		CurSX = CurSY = 0;
		Redraw(1);
		FadeIn();
		Delay(200);
	}

	void FGame::DumpVoiceLines()
	{
		const FString OutPath = TEXT("E:/AI/Project/FD2Art/voice/script/lines_ko.csv");
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(OutPath), true);

		// Ensure language is Korean
		const ELang PrevLang = Data.Language();
		Data.SetLanguage(ELang::Ko);

		TArray<FString> CsvLines;
		CsvLines.Add(TEXT("line_id,bank,index,chunk,speaker_type,speaker_name,box,utterance_id,page_in_utterance,text_raw,text_tts,chars,est_sec,voiced,voiced_reason"));

		auto EscapeCsv = [](const FString& S) -> FString
		{
			if (S.Contains(TEXT(",")) || S.Contains(TEXT("\"")) || S.Contains(TEXT("\n")) || S.Contains(TEXT("\r")))
			{
				FString Escaped = S.Replace(TEXT("\""), TEXT("\"\""));
				return FString::Printf(TEXT("\"%s\""), *Escaped);
			}
			return S;
		};

		auto CleanTts = [](const FString& S) -> FString
		{
			FString R = S;
			R = R.Replace(TEXT("『"), TEXT(""));
			R = R.Replace(TEXT("』"), TEXT(""));
			R = R.Replace(TEXT("\\n"), TEXT(" "));
			R = R.Replace(TEXT("\n"), TEXT(" "));
			R = R.Replace(TEXT("\r"), TEXT(""));
			R = R.Replace(TEXT("　"), TEXT(" ")); // U+3000 ideographic space
			R = R.Replace(TEXT("{A1}"), TEXT(""));
			R = R.Replace(TEXT("{A2}"), TEXT(""));
			R = R.Replace(TEXT("{N}"), TEXT(""));
			while (R.Contains(TEXT("  "))) R = R.Replace(TEXT("  "), TEXT(" "));
			return R.TrimStartAndEnd();
		};

		// Bank 0: System / Names / Menus
		const int32 NumBank0 = Data.BankStringCount(0);

		for (int32 I = 0; I < NumBank0; ++I)
		{
			TArray<FTextChunk> Chunks;
			Data.GetChunks(0, I, Chunks);
			for (int32 K = 0; K < Chunks.Num(); ++K)
			{
				const FString Raw = Chunks[K].Text;
				if (Raw.IsEmpty() && Chunks[K].End == TC_End) continue;
				const FString LineId = FString::Printf(TEXT("0_%d_%d"), I, K);
				const FString RawEsc = Raw.Replace(TEXT("\n"), TEXT("\\n"));
				const FString Tts = CleanTts(Raw);
				const int32 Chars = Tts.Len();
				const FString Reason = TEXT("Bank 0 시스템/이름/UI 문자열");

				CsvLines.Add(FString::Printf(TEXT("%s,0,%d,%d,-1,\"\",\"\",\"\",0,%s,%s,%d,0.00,0,%s"),
					*LineId, I, K, *EscapeCsv(RawEsc), *EscapeCsv(Tts), Chars, *EscapeCsv(Reason)));
			}
		}

		// Banks 1..33: Stage dialogues
		const int32 SavedStage = Stage;
		const int32 MaxBank = FMath::Min(34, Data.BankCount());

		for (int32 B = 1; B < MaxBank; ++B)
		{
			// Setup stage context (B - 1) for ById and ByUnit resolution
			Stage = B - 1;
			InitStage(Stage);
			for (int32 G = 0; G < 16; ++G) SpawnGroup(G);

			const int32 NumStr = Data.BankStringCount(B);

			for (int32 Idx = 0; Idx < NumStr; ++Idx)
			{
				TArray<FTextChunk> Chunks;
				Data.GetChunks(B, Idx, Chunks);
				if (Chunks.Num() == 0) continue;

				int32 CurPortrait = -1;
				int32 CurBox = 1; // default: 1 (아래)
				FString CurSpeaker = TEXT("");
				int32 CurFocus = -1;

				FString CurUtteranceId = TEXT("");
				int32 CurPageInUtt = 0;
				bool bInsideQuote = false;

				for (int32 K = 0; K < Chunks.Num(); ++K)
				{
					const FTextChunk& Ch = Chunks[K];
					const FString Raw = Ch.Text;

					if (!Raw.IsEmpty())
					{
						const FString LineId = FString::Printf(TEXT("%d_%d_%d"), B, Idx, K);
						const bool bHasOpen = Raw.Contains(TEXT("『"));
						const bool bHasClose = Raw.Contains(TEXT("』"));

						if (bHasOpen)
						{
							bInsideQuote = true;
							CurUtteranceId = LineId;
							CurPageInUtt = 1;
						}
						else if (bInsideQuote)
						{
							CurPageInUtt++;
						}
						else
						{
							CurUtteranceId = LineId;
							CurPageInUtt = 1;
						}

						const FString RawEsc = Raw.Replace(TEXT("\n"), TEXT("\\n"));
						const FString Tts = CleanTts(Raw);
						const int32 Chars = Tts.Len();
						const float EstSec = FMath::RoundToFloat((float)Chars / 6.5f * 100.0f) / 100.0f;

						int32 Voiced = 1;
						FString Reason = TEXT("");

						if (B == 31 && (Idx == 10 || Idx == 11))
						{
							Voiced = 0;
							Reason = TEXT("UI 라벨");
						}
						else if (Tts.IsEmpty())
						{
							Voiced = 0;
							Reason = TEXT("빈 텍스트");
						}

						FString SpeakerToUse = CurSpeaker;
						int32 PortraitToUse = CurPortrait;
						if (SpeakerToUse.IsEmpty())
						{
							SpeakerToUse = TEXT("해설");
							PortraitToUse = -1;
						}

						const FString BoxStr = (CurBox == 0) ? TEXT("위") : TEXT("아래");

						CsvLines.Add(FString::Printf(TEXT("%s,%d,%d,%d,%d,%s,%s,%s,%d,%s,%s,%d,%.2f,%d,%s"),
							*LineId, B, Idx, K, PortraitToUse, *EscapeCsv(SpeakerToUse), *EscapeCsv(BoxStr),
							*CurUtteranceId, CurPageInUtt, *EscapeCsv(RawEsc), *EscapeCsv(Tts), Chars, EstSec, Voiced, *EscapeCsv(Reason)));

						if (bHasClose)
						{
							bInsideQuote = false;
						}
					}

					// Portrait control codes update speaker for subsequent chunks
					if (Ch.End == TC_PortraitTopById || Ch.End == TC_PortraitBottomById || Ch.End == TC_PortraitTopByUnit || Ch.End == TC_PortraitBottomByUnit)
					{
						SpeakerFor(Ch.End, Ch.Arg, CurPortrait, CurBox, CurSpeaker, CurFocus);
					}
				}
			}
		}

		Stage = SavedStage;
		Data.SetLanguage(PrevLang);

		FFileHelper::SaveStringArrayToFile(CsvLines, *OutPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
		UE_LOG(LogTemp, Display, TEXT("DumpVoiceLines: successfully exported %d lines to %s"), CsvLines.Num() - 1, *OutPath);
	}

}
