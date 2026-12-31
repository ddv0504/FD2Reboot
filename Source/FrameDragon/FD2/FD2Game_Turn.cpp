// Main loop, player phase, phase transitions, field/system menus, battle save.
#include "FD2Game.h"
#include "Misc/CommandLine.h"

namespace FD2
{

	void FGame::Main()
	{
		// Watcom rand() with its default seed 1 decides how many times the game RNG is stirred.
		uint32 WSeed = 1;
		WSeed = WSeed * 0x41c64e6d + 0x3039;
		const int32 Warm = (int32)((WSeed >> 16) & 0x7fff) % 0x100;
		for (int32 I = 0; I < Warm; ++I) Rand();

		if (FParse::Param(FCommandLine::Get(), TEXT("FD2DumpVoice")))
		{
			DumpVoiceLines();
			FPlatformMisc::RequestExit(false);
			return;
		}

		while (true)
		{
			if (DevStage < 0) Music(0x12);
			try
			{
			int32 R = DevStage < 0 ? TitleFlow() : DevStart();
			if (R == 0)
			{
				int32 S;
				do
				{
					S = PlayerInputStep();
					if (Result == 1)
					{
						PanelEnabled = 0;
						GameOver();
						PanelEnabled = 1;
						Result = 0;
						S = 1;
					}
					else if (Result == 2)
					{
						PanelEnabled = 0;
						Music(-1, 1);
						const int32 Cleared = Stage;
						StageOutro(Cleared);
						if (Stage >= 30)
						{
							S = 1;
						}
						else
						{
							S = InterStage();
							if (S == 0)
							{
								StageIntro(Stage);
								Music(Data.Exe.U8(0x441e63 + Stage));
							}
						}
						PanelEnabled = 1;
						Result = 0;
						FlushKeys();
					}
				} while (S == 0);
			}
			}
			catch (const FReturnToTitle&)
			{
			}
			// The original exits to DOS here; the port returns to the title screen.
			UI = FUIState();
			Touch();
		}
	}

	int32 FGame::PlayerInputStep()
	{
		const uint8 K = WaitKey(EWait::Map, [this]() { Redraw(0); });
		if (K == SC_Esc || K == 0x2c || K == 0x4c)
		{
			bool bFound = false;
			int32 I = CycleUnit;
			for (int32 N = 0; N < NU; ++N)
			{
				if (I >= NU) I = 0;
				const FUnit& W = U[I];
				if ((W.Flags & 0x85) == 0 && W.Side == 2 && !bFound)
				{
					CursorToUnit(I);
					CycleUnit = I + 1;
					if (CycleUnit == NU) CycleUnit = 0;
					bFound = true;
				}
				++I;
				if (I == NU) I = 0;
			}
			FlushKeys();
			return 0;
		}
		if (K == SC_Space || K == SC_Enter)
		{
			if (F1Count != 0) --F1Count;
			const int32 I = UnitAtCursor();
			if (I == -1)
			{
				int32 R;
				do { R = FieldMenu(); } while (R == 0);
				if (R == 1) R = 0;
				return R;
			}
			FUnit& W = U[I];
			ExpGain = 0;
			if (W.Type != 0x79 && W.Race != 10)
			{
				if (W.Side == 2 && (W.Flags & 0x80) == 0 && W.Status[4] == 0)
				{
					Sfx(0, 7);
					int32 R;
					do { R = PlayerUnitTurn(I); } while (R == 0);
				}
				else
				{
					ViewStatus(I);
				}
				Redraw(0);
				if (ExpGain > 99) ExpGain = 99;
				GainExp(I);
				RunVictoryCheck(I);
				CheckAllActed();
				if (PendingEvent != 0xff) RunEvent(PendingEvent, I);
				PendingEvent = 0xff;
				FlushKeys();
			}
			return 0;
		}
		if (K == SC_G) return 0;
		if (K == SC_F1 || K == SC_PgUp) { Minimap(); return 0; }
		if (K == SC_F2 || K == SC_Home)
		{
			const int32 I = UnitAtCursor();
			if (I != -1 && U[I].Type != 0x79 && U[I].Race != 10) ViewStatus(I);
			return 0;
		}
		if (K == SC_Up) { Sfx(0, 0); CursorUp(); }
		else if (K == SC_Down) { Sfx(0, 0); CursorDown(); }
		else if (K == SC_Left) { Sfx(0, 0); CursorLeft(); }
		else if (K == SC_Right) { Sfx(0, 0); CursorRight(); }
		return 0;
	}

	int32 FGame::TargetSelect(int32 Mode, int32 N, const uint8* List, int32 PanelUnit)
	{
		int32 Idx = 0;
		int32 Teleporter = 0;
		if (Mode == 6) { Teleporter = N; N = 0; }
		int32 Radius = CursorMode;
		if (CursorMode > 1) Radius = CursorMode - 1;
		if (N != 0 && U[List[0]].Type != 0x79) CursorToUnit(List[0]);
		if (PanelUnit >= 0)
		{
			UnitPanel(Layer(true), U[PanelUnit], CurSX < 7 ? 160 : 9, 9);
		}
		while (true)
		{
			const uint8 K = WaitKey(PanelUnit >= 0 ? EWait::Range : EWait::Target, [this]() { Redraw(0); });
			if (PanelUnit >= 0) UI.Layers.Pop();
			PanelUnit = -1;
			if (K == SC_Esc) return -1;
			if (K == SC_Space || K == SC_Enter)
			{
				if (Mode == 6)
				{
					bool bBlocked = false;
					for (int32 I = 0; I < NU; ++I)
					{
						if (I != Teleporter && U[I].X == CurX && U[I].Y == CurY && !IsGone(I)) bBlocked = true;
					}
					if (!bBlocked)
					{
						int32 Cls = U[Teleporter].Class;
						if (U[Teleporter].Type == 0x1c) Cls = 1;
						if (IsFlying(Teleporter)) Cls = 0x13;
						const uint8* Cost = Data.TerrainCost(Cls);
						const FCell C = CellInfo(CurX, CurY);
						if (Cost && Cost[C.Terrain] != 0x14) return 1;
					}
					continue;
				}
				if (Mode != 5 && Cell(CurX, CurY)[3] != 0xff)
				{
					if (Mode == 4) return 1;
					if (CountNear(CurX, CurY, Radius, nullptr, Mode) != 0) return 1;
				}
				continue;
			}
			if ((K == 0x2c || K == 0x4c) && N != 0)
			{
				++Idx;
				if (Idx == N) Idx = 0;
				if (U[List[Idx]].Type != 0x79) CursorToUnit(List[Idx]);
				continue;
			}
			if (K == SC_Up) CursorUp();
			else if (K == SC_Down) CursorDown();
			else if (K == SC_Left) CursorLeft();
			else if (K == SC_Right) CursorRight();
			else continue;
			Sfx(0, 0);
		}
	}

	int32 FGame::PlayerUnitTurn(int32 I)
	{
		int32 Disabled[4] = { 0, 0, 0, 0 };
		ActedFlag = 0;
		PendingEvent = 0xff;
		FUnit& W = U[I];
		const int32 Mv = W.MV;
		int32 Cls = W.Class;
		if (!IsFlying(I)) { if (W.Type == 0x1c) Cls = 0x10; }
		else Cls = 0x13;
		const uint8* Cost = Data.TerrainCost(Cls);
		TArray<uint8> Dirs;
		Dirs.SetNumZeroed(FMath::Max(Mv, 1) + 64);
		MarkBlockers(1);
		RangeFill(Cost, CurX, CurY, Mv);
		ClearOverlayAtUnits(I, 1);
		const int32 SX = CurX, SY = CurY;
		const int32 Pick = TargetSelect(4, 0, nullptr, I);
		ClearOverlay();
		if (Pick == -1)
		{
			CursorTo(SX, SY);
			return 1;
		}
		MarkBlockers(1);
		const int32 Steps = FindPath(Cost, SX, SY, Mv, Dirs.GetData(), CurX, CurY, 0);
		ClearOverlay();
		CursorMode = 0;
		CursorTo(SX, SY);
		CursorMode = 1;
		if (Steps == 0 || Steps == 0xff)
		{
			if (Steps != 0) return 1;
			int32 R;
			do { R = CommandMenu(I, Disabled, 0); } while (R == 0);
			if (R != -1) { CheckEventTile(W.X, W.Y, 1); return 1; }
			if (ActedFlag == 0) return 0;
		}
		else
		{
			WalkDirs(I, Dirs.GetData(), Steps);
			ResetFacing();
			if (W.Type != 0x12 && W.Type != 0x13 && W.Type != 0x22) Disabled[1] = 1;
			int32 R;
			do { R = CommandMenu(I, Disabled, 1); } while (R == 0);
			if (R != -1) { CheckEventTile(W.X, W.Y, 1); return R; }
			if (ActedFlag == 0)
			{
				W.X = (uint8)SX;
				W.Y = (uint8)SY;
				CursorTo(SX, SY);
				return 0;
			}
		}
		MarkActed(I);
		CheckEventTile(W.X, W.Y, 1);
		return ActedFlag;
	}

	int32 FGame::CommandMenu(int32 I, int32* Disabled, int32 bMoved)
	{
		static const int32 Labels[4] = { 0, 1, 2, 3 };
		Disabled[0] = 0;
		ExpGain = 0;
		int32 MinR = 0, MaxR = 0;
		const int32 Wp = FindEquipped(I, 0);
		if (Wp == -1) Disabled[0] = 1;
		else
		{
			const uint8* It = Data.Item(SlotItem(I, Wp));
			MinR = It[0xb];
			MaxR = It[0xc];
			if (RangeTargets(CurX, CurY, nullptr, MaxR, MinR, 0) == 0) Disabled[0] = 1;
			ClearOverlay();
		}
		const int32 AtOpening[4] = { Disabled[0], Disabled[1], Disabled[2], Disabled[3] };
		if (CountItems(I) == 0) Disabled[2] = 1;
		if (SpellList(I, nullptr) == 0) Disabled[1] = 1;
		if (U[I].Status[5] != 0) Disabled[1] = 1;
		const int32 R = CrossMenu(Labels, Disabled, AtOpening);
		Redraw(0);
		if (R == -1) return -1;
		if (MenuSel == 0)
		{
			const int32 SX = CurX, SY = CurY;
			uint8 List[100];
			const int32 N = RangeTargets(CurX, CurY, List, MaxR, MinR, 0);
			CursorMode = 1;
			const int32 T = TargetSelect(0, N, List);
			ClearOverlay();
			if (T == -1) { CursorTo(SX, SY); return 0; }
			const int32 D = UnitAtCursor();
			FaceTowards(I, D);
			AnimatedBattle(I, D);
			ResetFacing();
			uint8 Drops[300];
			const int32 ND = CollectDrops(Drops, 0);
			DeathCheck();
			GiveDrops(I, ND, Drops);
			MarkActed(I);
			FlushKeys();
		}
		else if (MenuSel == 1)
		{
			int32 R2;
			do { R2 = MagicMenu(I); } while (R2 == 0);
			if (R2 == -1) return 0;
			MarkActed(I);
			int32 Lvl = U[I].Level;
			if (U[I].Class > 8) Lvl += 0x1e;
			ExpGain = Lvl ? ExpGain / Lvl : 0;
		}
		else if (MenuSel == 2)
		{
			int32 R2;
			do { R2 = ItemMenu(I); } while (R2 == 0);
			if (R2 == -1) return 0;
			ExpGain = 0;
		}
		else
		{
			if (bMoved == 0) RestHealAI(I);
			ChestOrSearch(I);
			MarkActed(I);
		}
		return 1;
	}

	void FGame::RestPlayers()
	{
		WaitTick(1);
		TArray<uint8> Rest;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if (W.Side == 2 && (W.Flags & 0x81) == 0 && W.Status[3] == 0 && W.Status[4] == 0 && W.HP != W.HPMax) Rest.Add((uint8)I);
		}
		if (Rest.Num()) FxRest(Rest, DrawTime);
		for (const uint8 I : Rest)
		{
			FUnit& W = U[I];
			W.HP = (uint16)FMath::Min<int32>(W.HP + W.HPMax / 5, W.HPMax);
			MarkActed(I);
		}
		Redraw(0);
	}

	void FGame::EndPlayerPhase()
	{
		RestPlayers();
		TimedEvents(1);
		PhaseStatus(1);
		if (Result != 0) return;
		AllyPhase();
		if (Result != 0) return;
		if (Data.Exe.U8(0x441e63 + Stage) != Data.Exe.U8(0x441e81 + Stage)) Music(-1);
		PhaseBanner(0x52, 20);
		ClearActed();
		Redraw(0);
		TimedEvents(0);
		PhaseStatus(0);
		if (Result != 0) return;
		Music(Data.Exe.U8(0x441e81 + Stage));
		EnemyPhase();
		if (Result != 0) return;
		++Turn;
		if (Data.Exe.U8(0x441e63 + Stage) != Data.Exe.U8(0x441e81 + Stage)) Music(-1);
		PhaseBanner(0x50, 150);
		CursorMode = 0;
		ClearActed();
		Redraw(0);
		Music(Data.Exe.U8(0x441e63 + Stage));
		TurnSign();
		CycleUnit = 0;
		TimedEvents(2);
		PhaseStatus(2);
		CursorMode = 1;
		CursorToUnit(0);
		FlushKeys();
	}

	void FGame::TimedEvents(int32 Phase)
	{
		for (int32 E = 0; E < 0x10; ++E)
		{
			const uint8* T = &State[3 + E * 3];
			if (T[0] == (uint8)Turn && T[2] == Phase) RunEvent(T[1], 0);
		}
	}

	void FGame::PhaseStatus(int32 Side)
	{
		for (int32 I = 0; I < NU; ++I)
		{
			FUnit& W = U[I];
			if (W.Status[3] != 0 && W.Side == Side && (W.Flags & 1) == 0)
			{
				TextNum = W.HPMax / 10;
				if (!bDevGuard || W.Side != 2) W.HP = (uint16)FMath::Max(0, (int32)W.HP - TextNum);
				CursorMode = 0;
				CursorToUnit(I);
				CursorMode = 1;
				PortraitOpen(W.Type);
				PortraitText(0x1e7, 0);
				FlushKeys();
				WaitTickOrKey(10);
				PortraitClose();
			}
		}
		DeathCheck();
		RunVictoryCheck(0);
		for (int32 I = 0; I < NU; ++I)
		{
			FUnit& W = U[I];
			for (int32 K = 0; K < 6; ++K)
			{
				if (W.Side == Side && (W.Flags & 1) == 0 && W.Status[K] != 0)
				{
					--W.Status[K];
					if (W.Status[K] == 0)
					{
						CursorMode = 0;
						CursorToUnit(I);
						CursorMode = 1;
						PortraitOpen(W.Type);
						PortraitText(K + 0x1e1, 0);
						FlushKeys();
						WaitTickOrKey(10);
						PortraitClose();
						RecalcStats(I);
					}
				}
			}
		}
	}

	void FGame::AllyPhase()
	{
		CursorMode = 0;
		for (int32 I = 0; I < NU; ++I)
		{
			CursorMode = 0;
			FlushKeys();
			PendingEvent = 0xff;
			const FUnit& W = U[I];
			if (W.Side == 1 && (W.Flags & 0x81) == 0 && W.Status[4] == 0) AITurn(I, 1);
			if (PendingEvent != 0xff) RunEvent(PendingEvent, I);
			RunVictoryCheck(I);
			if (Result != 0) break;
		}
	}

	void FGame::EnemyPhase()
	{
		for (int32 I = 0; I < NU; ++I)
		{
			CursorMode = 0;
			FlushKeys();
			PendingEvent = 0xff;
			const FUnit& W = U[I];
			if (W.Side == 0 && (W.Flags & 0x81) == 0 && W.Status[4] == 0)
			{
				AIEvalMagic(I, 0);
				AIEvalItems(I, 0);
				if (AiMagicScore > 5 || AiItemScore > 5) AITurn(I, 0);
			}
			if (PendingEvent != 0xff) RunEvent(PendingEvent, I);
			RunVictoryCheck(I);
			if (Result != 0) return;
		}
		for (int32 I = 0; I < NU; ++I)
		{
			FlushKeys();
			PendingEvent = 0xff;
			const FUnit& W = U[I];
			if (W.Side == 0 && (W.Flags & 0x81) == 0 && W.Status[4] == 0) AITurn(I, 0);
			if (PendingEvent != 0xff) RunEvent(PendingEvent, I);
			RunVictoryCheck(I);
			if (Result != 0) return;
		}
	}

	void FGame::RunVictoryCheck(int32 I) { TGuardValue<bool> Talk(bSkipTalk, bNoTalk); VictoryCheck(Stage, I); }
	void FGame::RunEvent(int32 Id, int32 I) { TGuardValue<bool> Talk(bSkipTalk, bNoTalk); Event(Id, I); }

	int32 FGame::FieldMenu()
	{
		static const int32 Labels[4] = { 7, 5, 6, 4 };
		int32 Disabled[4] = { 0, 0, 0, 0 };
		MenuSel = 0;
		const int32 R = CrossMenu(Labels, Disabled);
		Redraw(0);
		if (R == -1) return 1;
		if (MenuSel == 0) return SystemMenu();
		if (MenuSel == 1)
		{
			PortraitOpen(U[0].Type);
			PortraitText(0x1a1, 0);
			Face(0);
			const int32 Y = YesNo();
			YesNoClose();
			if (Y == 1 && MenuSel == 0)
			{
				PortraitText(0x1a2, 1);
				Delay(200);
				PortraitClose();
				const int32 TX = CurX, TY = CurY;
				CursorMode = 0;
				PanelEnabled = 0;
				for (int32 I = 0; I < NU; ++I)
				{
					const FUnit& W = U[I];
					if ((W.Flags & 0x85) == 0 && W.Side == 2)
					{
						CursorTo(W.X, W.Y);
						PendingEvent = 0xff;
						MoveToward(TX, TY, I, 1);
						if (PendingEvent != 0xff) RunEvent(PendingEvent, I);
						ResetFacing();
						MarkActed(I);
					}
				}
				Redraw(0);
				EndPlayerPhase();
				CursorMode = 1;
				PanelEnabled = 1;
				return 1;
			}
			PortraitText(0x19c, 1);
			Delay(200);
			PortraitClose();
			return 1;
		}
		if (MenuSel == 2) { SettingsMenu(); return 0; }
		if (MenuSel == 3)
		{
			PortraitOpen(0x4b);
			PortraitText(0x1a3, 0);
			Face(0);
			const int32 Y = YesNo();
			YesNoClose();
			if (Y == 1 && MenuSel == 0)
			{
				PortraitText(0x1a4, 1);
				Delay(200);
				PortraitClose();
				PanelEnabled = 0;
				EndPlayerPhase();
				PanelEnabled = 1;
				return 1;
			}
			PortraitText(0x19c, 1);
			Delay(200);
			PortraitClose();
		}
		return 1;
	}

	void FGame::SettingsMenu()
	{
		int32 Disabled[4] = { 0, 0, 0, 0 };
		MenuSel = 0;
		while (true)
		{
			const int32 Labels[4] = { MusicOn ? 18 : 19, SfxOn ? 20 : 21, QuickBattle ? 23 : 22, TerrainPanel ? 24 : 25 };
			const int32 R = CrossMenu(Labels, Disabled, nullptr, true);
			if (R == -1) break;
			if (MenuSel == 0) Host.OnMusicSwitch(MusicOn = !MusicOn);
			else if (MenuSel == 2) QuickBattle ^= 1;
			else if (MenuSel == 3) TerrainPanel ^= 1;
			else SfxOn = !SfxOn;
		}
	}

	int32 FGame::SystemMenu()
	{
		static const int32 Labels[4] = { 12, 13, 14, 15 };
		int32 Disabled[4] = { 0, 0, 0, 0 };
		TArray<uint8> Probe;
		if (!ReadSaveFile(Probe) || (bMaySkip && !HasBattle(Probe))) Disabled[2] = 1;   // remake: also without a saved battle, where the original breaks down
		for (int32 I = 0; I < NU; ++I)
		{
			if ((U[I].Flags & 1) == 0 && (U[I].Flags & 0x80) != 0) Disabled[1] = 1;
		}
		const int32 R = CrossMenu(Labels, Disabled);
		Redraw(0);
		if (R == -1) return 0;
		if (MenuSel == 0) { Overview(); return 1; }
		if (MenuSel == 1)
		{
			PortraitOpen(0x4b);
			PortraitText(0x19a, 0);
			Face(0);
			const int32 Y = YesNo();
			YesNoClose();
			if (Y == 1 && MenuSel == 0)
			{
				PortraitText(SaveBattle() ? 0x19b : 0x19c, 1);
			}
			else PortraitText(0x19c, 1);
			Delay(200);
			PortraitClose();
			FlushKeys();
			return 1;
		}
		if (MenuSel == 2)
		{
			PortraitOpen(0x4b);
			PortraitText(0x19d, 0);
			Face(0);
			const int32 Y = YesNo();
			YesNoClose();
			if (Y == 1 && MenuSel == 0)
			{
				PortraitText(0x19e, 1);
				Delay(200);
				PortraitClose();
				Music(-1);
				LoadBattle();
				FlushKeys();
				return 1;
			}
			PortraitText(0x19c, 1);
			Delay(200);
			PortraitClose();
			return 1;
		}
		PortraitOpen(0x4b);
		PortraitText(0x19f, 0);
		Face(0);
		const int32 Y = YesNo();
		YesNoClose();
		if (Y == 1 && MenuSel == 0)
		{
			PortraitText(0x1a0, 1);
			Music(-1, 1);
			Delay(200);
			PortraitClose();
			return -1;
		}
		PortraitText(0x19c, 1);
		Delay(200);
		PortraitClose();
		return 1;
	}

	void FGame::Crypt(uint8* P, int32 N)
	{
		uint16 K = 0xa5;
		for (int32 I = 0; I < N; ++I)
		{
			const uint16 T = (uint16)(K + 0x9014);
			K = (uint16)((T << 3) | (T >> 13));
			P[I] ^= (uint8)K;
		}
	}

	int32 FGame::Checksum(const uint8* P, int32 N)
	{
		int32 S = 0;
		for (int32 I = 0; I < N - 4; ++I) S += P[I];
		return S;
	}

	bool FGame::ReadSaveFile(TArray<uint8>& Buf)
	{
		if (!Host.ReadSave(Buf) || Buf.Num() < SaveSize) return false;
		Buf.SetNum(SaveSize);
		Crypt(Buf.GetData(), SaveSize);
		return true;
	}

	bool FGame::WriteSaveFile(TArray<uint8>& Buf)
	{
		Buf.SetNum(SaveSize);
		const int32 Sum = Checksum(Buf.GetData(), SaveSize);
		FMemory::Memcpy(&Buf[0x59c7], &Sum, 4);
		Crypt(Buf.GetData(), SaveSize);
		const bool bOk = Host.WriteSave(Buf);
		Crypt(Buf.GetData(), SaveSize);
		return bOk;
	}

	bool FGame::SaveBattle()
	{
		TArray<uint8> B;
		if (!ReadSaveFile(B))
		{
			B.SetNumZeroed(SaveSize);
			B[0x3b2b] = B[0x4553] = B[0x4f7b] = B[0x59a3] = 0xff;
		}
		FMemory::Memcpy(&B[0], State, StateSize);
		FMemory::Memcpy(&B[0x8a3], RosterUnits, 0xa00);
		FMemory::Memcpy(&B[0x12a3], BattleUnits, NU * 0x50);
		FMemory::Memcpy(&B[0x30a3], Flags32, 0x20);
		B[0x30c3] = (uint8)Turn;
		B[0x30c4] = (uint8)NU;
		B[0x30c5] = (uint8)Stage;
		B[0x30c6] = (uint8)ScrollX;
		B[0x30c7] = (uint8)ScrollY;
		B[0x30c8] = (uint8)CurX;
		B[0x30c9] = (uint8)CurY;
		B[0x30ca] = (uint8)CurSX;
		B[0x30cb] = (uint8)CurSY;
		B[0x30cc] = (uint8)NumRoster;
		FMemory::Memcpy(&B[0x30cd], &Gold, 4);
		B[0x30d1] = QuickBattle;
		B[0x30d2] = TerrainPanel;
		B[0x30d3] = MusicOn;
		B[0x30d4] = SfxOn;
		return WriteSaveFile(B);
	}

	bool FGame::LoadBattle()
	{
		TArray<uint8> B;
		if (!ReadSaveFile(B) || !HasBattle(B)) return false;
		int32 Stored = 0;
		FMemory::Memcpy(&Stored, &B[0x59c7], 4);
		if (Checksum(B.GetData(), SaveSize) != Stored)
		{
			PortraitOpen(0x4b);
			PortraitText(0x1b4, 0);
			Face(0);
			WaitTalk(false);
			PortraitClose();
		}
		FadeOut();
		FMemory::Memcpy(RosterUnits, &B[0x8a3], 0xa00);
		Stage = B[0x30c5];
		TextBank = Stage + 1;
		FMemory::Memcpy(State, &B[0], StateSize);
		bHaveState = true;
		LoadStageFiles(Stage);
		TileSet = State[0];
		TileAttr = Data.Shape.Entry(TileSet * 2 + 1);
		NumPartySlots = State[1];
		NumEnemyRoster = State[2];
		NU = B[0x30c4];
		U = BattleUnits;
		FMemory::Memzero(BattleUnits, sizeof(BattleUnits));
		FMemory::Memcpy(BattleUnits, &B[0x12a3], NU * 0x50);
		for (int32 I = 0; I < NU; ++I) U[I].Sprite = 0;      // figures are loaded anew
		FMemory::Memcpy(Flags32, &B[0x30a3], 0x20);
		Turn = B[0x30c3];
		ScrollX = B[0x30c6];
		ScrollY = B[0x30c7];
		CurX = B[0x30c8];
		CurY = B[0x30c9];
		CurSX = B[0x30ca];
		CurSY = B[0x30cb];
		NumRoster = B[0x30cc];
		FMemory::Memcpy(&Gold, &B[0x30cd], 4);
		QuickBattle = B[0x30d1];
		TerrainPanel = B[0x30d2];
		MusicOn = B[0x30d3];
		SfxOn = B[0x30d4];
		Music(Data.Exe.U8(0x441e63 + Stage));
		CursorMode = 0;
		ApplyOpenedChests();
		Redraw(1);
		FadeIn();
		TurnSign();
		CycleUnit = 0;
		CursorMode = 1;
		FlushKeys();
		return true;
	}
}
