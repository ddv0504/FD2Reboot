#include "FD2Game.h"

namespace FD2
{
	static const uint8* M(FGame& G, uint32 VA) { return G.Data.Exe.Ptr(VA); }

	// ------------------------------------------------------------------ small script helpers
	void FGame::SpawnFlash(int32 X, int32 Y, int32 Group)
	{
		ScrollTo(X, Y);
		SpawnGroup(Group);
		Delay(300);
		Light(63);
		Delay(200);
		Light(0);
		Redraw(0);
		Delay(400);
	}

	void FGame::WarpIn(int32 I, int32 X, int32 Y)
	{
		CursorTo(X, Y);
		Teleport(I, X, Y, X, Y);
	}

	void FGame::ScreenFlash()
	{
		for (int32 K = 0; K < 0x40; ++K) { Light(K); Delay(8); }
		Delay(400);
		DimTo(0x3e, 8);
	}

	void FGame::ShakeScreen(int32 N)
	{
		Redraw(0);
		for (int32 K = 0; K < N; ++K)
		{
			UI.MapFx.ShakeY = K & 1;     // the last one stays until the map is drawn again
			FxShow(0.02);
		}
	}

	void FGame::DimTo(int32 From, int32 Step)
	{
		for (int32 K = From; K >= 0; --K) { Light(K); Delay(Step); }
	}

	void FGame::LightBurst(int32 X, int32 Y, int32 R, int32 DR)
	{
		FxPillar(ScrollX + X, ScrollY + Y, R, DR, false);
		Delay(500);
		for (int32 K = 0; K < 0x40; K += 2) { Light(K); Delay(4); }
		UI.MapFx = FMapFxUI();
	}

	void FGame::LightGoesOut()
	{
		Layer().Add(FUiItem::Fill, 0, 0).Colour = 0xff;
		UI.Layers.Last().Items[0].W = 320;
		UI.Layers.Last().Items[0].H = 200;
		Shade(0.f);
		FadeOut();
		UI.Layers.Pop();
	}

	void FGame::Prologue()
	{
		Stage = 0x20;
		StartStage();
		ScrollTo(3, 0x22);
		WalkScript(99);
		for (int32 K = 0; K < 0xf; ++K) StepUnit(2, Dir_Up);
		Say(0);
		CursorMode = 0;
		for (int32 K = 0; K < 0xd; ++K) StepUnit(2, Dir_Up);
		Say(1);
		CursorMode = 0;
		Music(-1);
		FadeWalk = 1;
		WalkScript(100);
		FadeWalk = 0;
		ScrollTo(0, 0x2b);
		Music(0xb);
		FadeIn();
		WalkScript(0x65);
		Say(2); CursorMode = 0;
		WalkScript(0x66);
		Say(3); CursorMode = 0;
		WalkScript(0x67);
		Say(4); CursorMode = 0;
		WalkScript(0x68);
		Say(5);
		FadeWalk = 1;
		CursorMode = 0;
		WalkScript(0x69);
		FadeWalk = 0;
		Stage = 0x1f;
		StartStage();
		CursorMode = 0;
		ScrollTo(5, 0x2a);
		SpawnGroup(1);
		WalkScript(0x5a);
		Say(0); CursorMode = 0;
		WalkScript(0x5b);
		Say(1); CursorMode = 0;
		WalkScript(0x5c);
		Say(2); CursorMode = 0;
		SpawnGroup(3);
		ScrollTo(4, 0x29);
		Say(3); CursorMode = 0;
		WalkScript(0x5d);
		Say(4); CursorMode = 0;
		Remove(2);
		SpawnGroup(5);
		Say(5); CursorMode = 0;
		WalkScript(0x5e);
		Say(6); CursorMode = 0;
		WalkScript(0x5f);
		Say(7); CursorMode = 0;
		WalkScript(0x60);
		Say(8); CursorMode = 0;
		WalkScript(0x61);
		Say(9);
		Music(-1);
		CursorMode = 0;
		FadeWalk = 1;
		WalkScript(0x62);
		FadeWalk = 0;
		Stage = 0;
		JoinParty(0);
		JoinParty(9);
		JoinParty(4);
		JoinParty(0x1e);
		StartStage();
		CursorMode = 0;
		ScrollTo(4, 0xc);
		WalkScript(0);
		Delay(200);
		Say(0);
		CursorMode = 0;
		Delay(200);
		ScrollTo(0, 0);
		SpawnGroupFx(1);
		WalkScript(1);
		ScrollTo(0, 0xf);
		SpawnGroupFx(2);
		WalkScript(2);
		Say(1);
		CursorMode = 0;
		Delay(200);
		WalkScript(5);
		Remove(9);
		Redraw(0);
		Delay(100);
		Say(2);
		ResetFacing();
		CursorMode = 1;
		CursorToUnit(0);
		Gold = 0;
	}

	// ------------------------------------------------------------------ stgD: intros
	void FGame::StageIntro(int32 S)
	{
		TGuardValue<bool> Talk(bSkipTalk, bNoTalk);
		PanelEnabled = 0;
		switch (S)
		{
		case 0: Prologue(); break;
		case 1:
			StartStage(); ScrollTo(0xd, 0xb); WalkScript(9); Delay(0x32); Say(0); CursorMode = 0; Delay(200);
			WalkScript(10); Delay(200); Say(1); CursorMode = 0; Delay(200); SpawnGroup(1); Redraw(0); Delay(200);
			WalkScript(0xb); Say(2); CursorMode = 0; ResetFacing(); ScrollTo(6, 0xc); ExactSpawn = 1; SpawnGroup(2);
			ExactSpawn = 0; WalkScript(0xc); ResetFacing(); Say(3); CursorMode = 1; CursorToUnit(0);
			break;
		case 2:
			StartStage(); ScrollTo(3, 0x11); Delay(200); Say(0); CursorMode = 0; WalkScript(0x12); SpawnGroup(1);
			ScrollTo(3, 6); Delay(200); WalkScript(0x11); Say(1); CursorMode = 0; WalkScript(0x13); Say(2); CursorMode = 0;
			ScrollTo(3, 0x11); Say(3); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 3:
			StartStage(); ScrollTo(4, 0xb); WalkScript(0x14); Say(0); CursorMode = 0; SpawnGroup(1); ScrollTo(4, 0);
			Delay(200); Say(1); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 4:
			StartStage(); Say(0); CursorMode = 0; ScrollTo(3, 3); Delay(200); SpawnGroup(1); Redraw(0); Delay(200);
			WalkScript(0x16); Say(1); CursorMode = 0; ScrollTo(8, 0xe); WalkScript(0x15); Say(2); ResetFacing();
			CursorMode = 1; CursorToUnit(0);
			break;
		case 5:
			StartStage(); CursorMode = 0; Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 6:
			StartStage(); Say(0); CursorMode = 0; ExactSpawn = 1; SpawnGroup(1); ExactSpawn = 0; ScrollTo(8, 1);
			WalkScript(0x1c); ScrollTo(8, 0); WalkScript(0x1d); Say(1); CursorMode = 1; CursorToUnit(0);
			break;
		case 7:
			StartStage(); ScrollTo(7, 0x20); WalkScript(0x1f); Say(0); ScrollTo(7, 0x17); WalkScript(0x20); Say(1);
			ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 8:
			StartStage();
			for (int32 I = 0; I < 0xb; ++I) U[I].Dir = 2;
			ScrollTo(6, 0); Say(0); CursorMode = 0; WalkScript(0x23); Say(1); CursorMode = 1; CursorToUnit(0); ResetFacing();
			break;
		case 9:
			StartStage(); ScrollTo(10, 0); UB()[0xfc6] = 100; UB()[0x1016] = 100; Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 10:
			StartStage(); Say(0); CursorMode = 0; ScrollTo(10, 7); SpawnGroup(1); WalkScript(0x26); Say(1);
			WalkScript(0x27); Say(2); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 11:
			StartStage(); ScrollTo(4, 4); ExactSpawn = 1; SpawnGroup(1); ExactSpawn = 0; WalkScript(0x28);
			ScrollTo(0xb, 0x28); WalkScript(0x29); ResetFacing(); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 12:
			StartStage(); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 13:
			StartStage(); ScrollTo(0x14, 0x14); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 14:
		{
			StartStage();
			const int32 B = RosterHas(0xc) ? 0 : 3;
			Say(B); ScrollTo(0x18, 0x11); Say(B + 1); CursorMode = 0; WalkScript(0x30); Say(B + 2);
			CursorMode = 1; CursorToUnit(0);
			break;
		}
		case 15:
			StartStage(); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 16:
			StartStage(); if (!RosterHas(0x12)) SpawnGroup(1); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 17:
			StartStage(); Say(0); CursorMode = 0; ScrollTo(0x10, 4); WalkScript(0x36); Say(1); CursorMode = 0;
			ScrollTo(0x10, 4); WalkScript(0x37); Say(2); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 18: case 19: case 20:
			StartStage(); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 21:
			StartStage(); ScrollTo(0x10, 0x1c); WalkScript(0x43); ResetFacing(); Say(0); CursorMode = 1; CursorToUnit(0);
			break;
		case 22:
			StartStage();
			for (int32 I = 0; I < 0x10; ++I) Remove(I);
			ScrollTo(0xe, 0x20);
			LightBurst(CurSX + 6, CurSY + 5, 10, 8);
			for (int32 I = 0; I < 0x10; ++I) { if (U[I].HP != 0) { U[I].Flags = 0; U[I].Dir = 2; } }
			Redraw(0); Light(0); Delay(500);
			Say(0); ScrollTo(0xe, 0x1d); WalkScript(0x44); Say(1); WalkScript(0x45); Say(2); WalkScript(0x46); Say(3);
			CursorMode = 0; ScrollTo(0xe, 0xd); SpawnGroup(1); Delay(200); Light(63); Delay(100); Redraw(0);
			Light(0); Delay(500); UB()[0x503] = 2; UB()[0x553] = 2; Say(4); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 23:
			StartStage(); Say(0); SpawnGroup(1); ScrollTo(0, 4); Delay(400); ScrollTo(0, 0x16); Delay(400);
			ScrollTo(0x1a, 0x18); Delay(400); ScrollTo(0x1a, 2); Delay(400); Say(1); CursorMode = 1; CursorToUnit(0);
			break;
		case 24:
			StartStage(); ScrollTo(5, 0); Say(1);
			Sfx(0x58, 1); ShakeScreen(0x14); Delay(600); Sfx(0x58, 1); ShakeScreen(0x14); Delay(600);
			Sfx(0x58, 1); ShakeScreen(0x14); Delay(600); Sfx(0x58, 1); ShakeScreen(0x3c);
			Say(2); CursorMode = 1; CursorToUnit(0);
			break;
		case 25:
			StartStage(); ScrollTo(9, 0x27); WalkScript(0x4c); Say(0); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 26:
			StartStage(); ScrollTo(9, 0x31); WalkScript(0x4c); Say(0);
			if (AnyoneHasItem(100) != -1) Say(3);
			Say(4); ScrollTo(9, 0x31); LightBurst(CurSX, CurSY + 3, 2, 2); Light(0); Say(5);
			LightBurst(CurSX, CurSY, 2, 2); Light(0); WalkScript(0x51); Say(6);
			LightBurst(CurSX + 2, CurSY, 2, 2); Light(0); Say(7); ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 27:
			StartStage();
			for (int32 I = 0; I < 0x14; ++I) Remove(I);
			ScrollTo(0x1d, 0xf);
			LightBurst(CurSX + 6, CurSY + 5, 10, 8);
			for (int32 I = 0; I < 0x14; ++I) if (U[I].HP != 0) U[I].Flags = 0;
			Redraw(0); Light(0); Delay(500);
			WalkScript(0x55); WalkScript(0x55); WalkScript(0x55); ResetFacing(); Say(0); CursorMode = 0;
			SpawnFlash(0, 0x10, 6); SpawnFlash(7, 0x10, 7); CursorMode = 1; CursorToUnit(0);
			break;
		case 28:
			StartStage(); CursorMode = 0; ScrollTo(9, 0x38); WalkScript(0x56); Say(7); SpawnFlash(9, 0x13, 8); Say(8);
			ResetFacing(); CursorMode = 1; CursorToUnit(0);
			break;
		case 29:
			StartStage(); WalkScript(0x57); ScrollTo(0x10, 0x13); Say(0); CursorMode = 0; ScrollTo(0x10, 1);
			WarpIn(0x15, 0x15, 5); WarpIn(0x16, 0x17, 5); WarpIn(0x17, 0x14, 5); WarpIn(0x18, 0x18, 5);
			Say(1); ScreenFlash(); Say(2); CursorMode = 0; ScrollTo(0x10, 0xe);
			WarpIn(0x18, 0x16, 0x12); WarpIn(0x19, 0x15, 0x12); WarpIn(0x1a, 0x17, 0x12);
			CursorMode = 1; ResetFacing(); CursorToUnit(0);
			break;
		default:
			StartStage(); CursorToUnit(0);
			break;
		}
		PanelEnabled = 1;
		FlushKeys();
	}

	// ------------------------------------------------------------------ stgE: epilogues
	void FGame::StageOutro(int32 S)
	{
		TGuardValue<bool> Talk(bSkipTalk, bNoTalk);
		auto Scene = [&](uint32 X, uint32 Y, uint32 D, int32 DirConst, int32 From, int32 To, int32 Extra, int32 EX, int32 EY, int32 ED, int32 SX, int32 SY)
		{
			SetupScene(M(*this, X), M(*this, Y), D ? M(*this, D) : nullptr, DirConst, From, To, Extra, EX, EY, ED, SX, SY);
		};
		switch (S)
		{
		case 0: Say(9); SyncRoster(); Stage = 1; break;
		case 1:
		{
			bool bLost = false;
			for (int32 I = 5; I < 0xb; ++I) if (U[I].Flags & 1) bLost = true;
			if (bLost) Say(7); else { Say(6); GiveToAnyPlayer(0xc6); }
			ScrollTo(0xe, 2); SpawnGroup(4); Delay(100); WalkScript(0xe); Say(8); CursorMode = 0; Delay(200);
			WalkScript(0xf); Say(9); CursorMode = 0; Delay(200); ScrollTo(0xe, 1); Delay(200); WalkScript(0x10);
			Delay(200); Say(10); JoinParty(8); SyncRoster(); Stage = 2;
			break;
		}
		case 2:
			SyncRoster();
			if (!IsGone(6)) { Scene(0x4420ba, 0x4420c1, 0x4420c8, 0, 0, 6, 0, 0, 0, 0, 2, 0); Say(7); JoinParty(2); }
			else Say(6);
			++Stage;
			break;
		case 3: Say(4); SyncRoster(); ++Stage; break;
		case 4:
			Scene(0x4420cf, 0x4420d6, 0x4420dd, 0, 0, 6, 0x29, 0xc, 8, 0, 6, 4);
			Say(9); JoinParty(10); SyncRoster(); ++Stage;
			break;
		case 5:
			JoinParty(0xd); SpawnGroup(3); ScrollTo(5, 0xe); WalkScript(0x1b); Say(6); SyncRoster(); ++Stage;
			break;
		case 6:
			SyncRoster();
			if (Flags32[0x11] == 1 && !IsGone(0x2b))
			{
				Scene(0x4420e4, 0x4420ed, 0x4420f6, 0, 0, 8, 0x2b, 0xc, 7, 2, 6, 2);
				Say(4); JoinParty(0xc);
			}
			else Say(5);
			++Stage;
			break;
		case 7:
			Scene(0x4420ff, 0x442109, 0, 2, 0, 9, 0x1c, 0xe, 0x10, 0, 8, 0xe);
			Say(3); CursorMode = 0; WalkScript(0x21); Say(4); FadeWalk = 1; CursorMode = 0; WalkScript(0x22); FadeWalk = 0;
			Darken(0x40); JoinParty(5); SyncRoster(); ++Stage;
			break;
		case 8:
			UB()[0x375] = 0; ScrollTo(6, 1); SpawnGroup(4); WalkScript(0x24); Say(4); SyncRoster(); ++Stage;
			break;
		case 9:
		{
			FadeOut();
			ClearActed();
			const uint8* X = M(*this, 0x442113);
			const uint8* Y = M(*this, 0x44211e);
			for (int32 I = 0; I < 0xb; ++I) { U[I].X = X[I]; U[I].Y = Y[I]; U[I].Dir = 2; }
			uint8* B = UB();
			B[4000] = 0xf; B[0xfa1] = 0x23; B[0xfc6] = 0;
			B[0xff0] = 0xe; B[0xff1] = 0x23; B[0x1016] = 0;
			B[0x1040] = 0x10; B[0x1041] = 0x23; B[0x1045] = 0;
			B[0x195] = 0;
			CursorMode = 0; ScrollX = CurX = 9; ScrollY = CurY = 0x22; CurSX = CurSY = 0;
			Redraw(1); FadeIn(); Delay(200);
			Say(4); CursorMode = 0; WalkScript(0x25); Say(5); SyncRoster(); JoinParty(0xb); JoinParty(6); ++Stage;
			break;
		}
		case 10: Say(3); SyncRoster(); JoinParty(0xe); ++Stage; break;
		case 11:
			Scene(0x442129, 0x442137, 0x442145, 0, 0, 0xd, 0xe, 10, 2, 0, 4, 0);
			Say(3); WalkScript(0x2d); Say(4); SyncRoster(); JoinParty(0x11); ++Stage;
			break;
		case 12: Say(9); SyncRoster(); JoinParty(3); ++Stage; break;
		case 13:
			SpawnGroup(1);
			Scene(0x442153, 0x442163, 0x442173, 0, 0, 0xf, 0, 0, 0, 0, 0xc, 10);
			Say(2); CursorMode = 0; WalkScript(0x2f); Say(3); SyncRoster(); ++Stage;
			break;
		case 14:
			Say(RosterHas(0xc) ? 0xc : 0xd); SyncRoster(); JoinParty(0xf); ++Stage;
			break;
		case 15:
		{
			Scene(0x442183, 0x442193, 0, 0, 0, 0xf, 0x41, 0x1c, 0x1e, 2, 0x16, 0x19);
			int32 Dead = 0;
			for (int32 K = 0; K < 8; ++K) if (IsGone(K + 0x42)) ++Dead;
			const bool bMany = Dead > 4;
			SyncRoster();
			if (Turn < 0x13 && !bMany && 0x13f < U[0].HPMax) { Say(4); JoinParty(0x12); }
			else { Say(2); CursorMode = 0; WalkScript(0x31); Say(3); }
			++Stage;
			break;
		}
		case 16:
			SyncRoster();
			if (!RosterHas(0x12))
			{
				Scene(0x4421a3, 0x4421b3, 0, 0, 0, 0xf, 0x34, 0x17, 0x17, 2, 0x11, 0x11);
				Say(7); CursorMode = 0; WalkScript(0x32); ScrollTo(0x11, 0xe); SpawnGroup(3); WalkScript(0x33);
			}
			else
			{
				Say(5); CursorMode = 0; ScrollTo(0x11, 0xe); SpawnGroup(3); WalkScript(0x34);
			}
			Say(6); WalkScript(0x35); Say(8); JoinParty(0x10); ++Stage;
			break;
		case 17:
			SyncRoster();
			Scene(0x4421c3, 0x4421d4, 0x4421e5, 0, 0, 0x10, 0x11, 0x19, 8, 1, 0x12, 4);
			Say(7); CursorMode = 0; WalkScript(0x38); Say(8); CursorMode = 0; WalkScript(0x39); Say(9); CursorMode = 0;
			WalkScript(0x3a); Say(10); JoinParty(0x15); JoinParty(7); ++Stage;
			break;
		case 18: SyncRoster(); Say(3); ++Stage; break;
		case 19:
		{
			FadeOut();
			ClearActed();
			const uint8* X = M(*this, 0x4421f6);
			const uint8* Y = M(*this, 0x442206);
			for (int32 I = 0; I < 0x10; ++I) { U[I].X = X[I]; U[I].Y = Y[I]; U[I].Dir = 1; }
			const uint8* X2 = M(*this, 0x442216);
			const uint8* Y2 = M(*this, 0x44221f);
			for (int32 I = 0; I < 9; ++I) { U[I + 0x34].X = X2[I]; U[I + 0x34].Y = Y2[I]; U[I + 0x34].Dir = 3; }
			CursorMode = 0; ScrollX = CurX = 0x1a; ScrollY = CurY = 0x1f; CurSX = CurSY = 0;
			Redraw(1); FadeIn(); Delay(200);
			Say(0xb); CursorMode = 0; WalkScript(0x3b); Say(0xc); CursorMode = 0; JoinParty(0x19); SyncRoster();
			if (Turn < 0x10)
			{
				SpawnGroup(1); WalkScript(0x3c); Say(0xe); CursorMode = 0; WalkScript(0x3d); Say(0xf); CursorMode = 0;
				WalkScript(0x3e); Say(0x10); JoinParty(0x1c);
			}
			Say(0xd); ++Stage;
			break;
		}
		case 20:
		{
			Scene(0x442228, 0x442241, 0x44225a, 0, 0, 0x18, 0x19, 0x17, 0xe, 1, 0xe, 10);
			Say(5);
			int32 Count = 0;
			for (int32 It = 0xd1; It < 0xd7; ++It) for (int32 I = 0; I < 0x10; ++I) if (FindItemSlot(I, It) != -1) ++Count;
			int32 Last;
			if (Count == 6)
			{
				for (int32 It = 0xd1; It < 0xd7; ++It)
					for (int32 I = 0; I < 0x10; ++I)
					{
						const int32 S2 = FindItemSlot(I, It);
						if (S2 != -1) RemoveItem(I, S2);
					}
				GiveToAnyPlayer(100);
				Say(7); CursorMode = 0; WalkScript(0x3f); Say(8); CursorMode = 0; WalkScript(0x40); Say(9);
				MonkLight();
				Last = 10;
			}
			else Last = 6;
			Say(Last); JoinParty(0x18); JoinParty(0x17); SyncRoster(); ++Stage;
			break;
		}
		case 21:
			Scene(0x442273, 0x442283, 0x442293, 0, 0, 0xf, 0x48, 0x16, 0x19, 2, 0x10, 0x12);
			Say(4); WalkScript(0x41); Say(5); ScrollTo(0x10, 0x10); WalkScript(0x42); Say(6); ScrollTo(0x10, 0xe);
			LightBurst(CurSX, CurSY + 3, 10, 8); Delay(500); LightGoesOut();
			SyncRoster(); ++Stage;
			break;
		case 22:
		{
			Scene(0x4422a3, 0x4422b4, 0x4422c5, 0, 0, 0x10, 0x11, 0x15, 0x15, 2, 0xe, 0xe);
			if (AnyoneHasItem(100) == -1) { Say(9); CursorMode = 0; WalkScript(0x47); }
			else { Say(8); JoinParty(0x16); }
			if (!RosterHas(0xd))
			{
				if (Turn < 0xf) { Say(0xd); JoinParty(0x13); }
				else { Say(0xc); CursorMode = 0; WalkScript(0x48); Remove(0x11); }
			}
			else { Say(10); CursorMode = 0; WalkScript(0x48); Remove(0x11); Say(0xb); }
			SyncRoster();
			++Stage;
			Say(0xe); Delay(400); FxCircle(1, 0xf, 10); ShakeScreen(0x1e);
			Say(0xf); Delay(400); FxCircle(1, 0xf, 10); ShakeScreen(0x1e);
			Say(0x10); Delay(400); FxCircle(1, 0x1e, 0x10);
			for (int32 K = 0; K < 0x40; K += 2) { Light(K); Delay(4); }
			Map = Data.Field.Entry(0x45);
			MapEntry = 0x45;
			if (Map.Num() >= 4) { MapW = (int16)(Map[0] | (Map[1] << 8)); MapH = (int16)(Map[2] | (Map[3] << 8)); }
			BackStage = Stage;
			TileSet = 0x17;
			TileAttr = Data.Shape.Entry(0x2f);
			ClearOverlay();
			ScrollTo(0xe, 0x1d); Light(0); WalkScript(0x49); ScrollTo(0xe, 0xe); WalkScript(0x49); WalkScript(0x49);
			Say(0x11);
			break;
		}
		case 23:
			Say(2); CursorMode = 0;
			for (int32 V = 2; V < 10; ++V) for (int32 F = 0; F < 0x1e; ++F) { BackSpeed = V; Redraw(1); WaitTick(1); }
			Say(3); CursorMode = 0;
			{
				int32 Dark = 0;
				for (int32 V = 10; V < 0xf; ++V) for (int32 F = 0; F < 0xc; ++F) { BackSpeed = V; Darken(Dark++); Redraw(0); WaitTick(1); }
			}
			Darken(0x40);
			SyncRoster(); ++Stage;
			break;
		case 24:
			Say(6); ScrollTo(4, 0x10); SpawnGroup(2); WalkScript(0x4b); Say(7); JoinParty(0x1a); SyncRoster(); JoinParty(0x1d); ++Stage;
			break;
		case 25:
			for (int32 I = 0x10; I < NU; ++I) if (U[I].Type == 0x1f) { U[I].X = 0x10; U[I].Y = 6; }
			Scene(0x4422d6, 0x4422e6, 0x4422f6, 0, 0, 0xf, 0, 0, 0, 0, 9, 5);
			Say(Flags32[0xc] + 5); CursorMode = 0; WalkScript(0x4d); Say(7); CursorMode = 0; WalkScript(0x4e);
			Say(Flags32[0xc] + 8); CursorMode = 0; WalkScript(0x4f); Say(10); CursorMode = 0; WalkScript(0x50);
			Say(0xb); SyncRoster(); ++Stage;
			break;
		case 26:
		{
			for (int32 I = 0; I < 0x10; ++I) U[I].Flags = 0;
			Scene(0x442306, 0x442316, 0, 2, 0, 0xf, 0, 0, 0, 0, 9, 8);
			Say(8); CursorMode = 0; WalkScript(0x52);
			if (AnyoneHasItem(100) != -1)
			{
				Say(9); CursorMode = 0; WalkScript(0x53); Say(10); CursorMode = 0; ScrollTo(9, 8); WalkScript(0x54); Say(0xb);
				DimTo(0x50, 5); Say(0xc); DimTo(0x50, 4); Delay(500); DimTo(0x50, 3); Delay(0xfa); DimTo(0x50, 2);
				Delay(100); DimTo(0x50, 2); Delay(0x32); DimTo(0x50, 2);
				LightBurst(CurSX, CurSY - 1, 10, 10); Delay(500); LightGoesOut();
				SyncRoster(); ++Stage; HealRosterFull();
				return;
			}
			Say(0xd); CursorMode = 0; WalkScript(0x54); Say(0xe); CursorMode = 0; WalkScript(0x52); Say(0xf); CursorMode = 0;
			FxBlink(1, M(*this, 0x442326));   // unit 1
			Teleport(1, 0xff, 0xff, U[1].X, U[1].Y);
			Say(0x10); CursorMode = 0; HealRosterFull();
			Ending();
			throw FReturnToTitle();
		}
		case 27: Say(7); SyncRoster(); ++Stage; break;
		case 28:
			Say(10); KillFrom(0x14); U[20].Sprite = U[20].Type; UB()[0x647] = 0x7e; UB()[0x648] = 0x7e; Say(0xb); SpawnGroup(9); ScrollTo(9, 8);
			CursorTo(0xf, 10); Teleport(NU - 1, 0xf, 10, 0xf, 10); Say(0xc); CursorMode = 0;
			ShakeScreen(0x14); Delay(600); ShakeScreen(0x14); Delay(600); ShakeScreen(0x14); Say(0xd); CursorMode = 0;
			ShakeScreen(0x14); Delay(200); ShakeScreen(0x14); Delay(200); ShakeScreen(0x14); Say(0xe); CursorMode = 0;
			ShakeScreen(0x14); Delay(200); ShakeScreen(0x14); Delay(100); ShakeScreen(0x28); Delay(200);
			ScreenFlash(); Delay(300); ScreenFlash(); Delay(300); ScreenFlash(); Delay(300); Say(0xf);
			for (int32 K = 0; K < 0x40; ++K) { Light(K); Delay(4); }
			{
				FUiItem& Black = Layer().Add(FUiItem::Fill, 0, 0);
				Black.W = 320;
				Black.H = 200;
			}
			Delay(800); DimTo(0x3e, 4);
			UI.Layers.Pop(); Shade(1.f);
			SyncRoster(); ++Stage;
			break;
		case 29:
			Scene(0x442327, 0x44233b, 0x44234f, 0, 0, 0x13, 0, 0, 0, 0, 0x10, 0x12);
			Say(9); CursorMode = 0; WalkScript(0x58); Say(10); ScrollTo(0x10, 0x12); CursorTo(0x16, 0x17);
			LightBurst(CurSX, CurSY + 1, 10, 8);
			HealRosterFull(); ++Stage; HealRosterFull();
			CursorMode = 0;
			InitStage(Stage);
			ScrollX = CurX = 0xb; ScrollY = CurY = 5; CurSX = CurSY = 0;
			Redraw(1);
			DimTo(0x3e, 4);
			for (int32 K = 0; K < 0x28; ++K) { Redraw(0); WaitTick(1); }
			Say(0); CursorMode = 0; ScrollTo(0xb, 0xc); WalkScript(0x59); Say(1);
			Ending();
			throw FReturnToTitle();
		default:
			SyncRoster(); ++Stage; break;
		}
	}

	// ------------------------------------------------------------------ stgA: victory / defeat
	void FGame::DefaultVictory()
	{
		Result = 2;
		for (int32 I = 0; I < NU; ++I) if (U[I].Side == 0 && (U[I].Flags & 1) == 0) Result = 0;
		if (U[0].Flags & 1) Result = 1;
	}

	void FGame::VictoryCheck(int32 S, int32 I)
	{
		if (U != BattleUnits) return;
		switch (S)
		{
		case 1:
		{
			DefaultVictory();
			bool bAny = false;
			for (int32 K = 5; K <= 10; ++K) if ((U[K].Flags & 1) == 0) bAny = true;
			if (!bAny) Result = 1;
			break;
		}
		case 9: DefaultVictory(); if (IsGone(0x32) || IsGone(0x33)) Result = 1; break;
		case 11: DefaultVictory(); if (IsGone(0xe)) Result = 1; break;
		case 12:
		{
			DefaultVictory();
			bool bAny = false;
			for (int32 K = 0; K < 0xc; ++K) if (!IsGone(K + 0xf)) bAny = true;
			if (!bAny) { Result = 1; Say(10); }
			if (Turn > 5 && IsGone(0x3b)) { Result = 1; Say(2); }
			break;
		}
		case 14: DefaultVictory(); if (IsGone(0x40)) Result = 1; break;
		case 15: DefaultVictory(); if (IsGone(0x41)) Result = 1; break;
		case 16: DefaultVictory(); if (!RosterHas(0x12) && IsGone(0x34)) { Say(2); Result = 1; } break;
		case 17:
			if (IsGone(0) || IsGone(0x10) || IsGone(0x11)) Result = 1;
			if (IsGone(0x34)) Result = 2;
			break;
		case 18: DefaultVictory(); if (Turn > 6 && IsGone(0x40)) Result = 1; break;
		case 19:
		{
			DefaultVictory();
			bool bAny = false;
			for (int32 K = 0x26; K < 0x2e; ++K) if (!IsGone(K + 0xf)) bAny = true;
			if (!bAny) { Result = 1; Say(10); }
			if (IsGone(0) || IsGone(0x34)) Result = 1;
			bAny = false;
			for (int32 K = 0x15; K < 0x25; ++K) if (!IsGone(K + 0xf)) bAny = true;
			for (int32 K = 0x2e; K < 0x44; ++K) if (!IsGone(K + 0xf)) bAny = true;
			if (!bAny) Result = 2;
			break;
		}
		case 20: DefaultVictory(); if (IsGone(0x10) || IsGone(0x11)) Result = 1; break;
		case 21: case 26: case 27: DefaultVictory(); if (IsGone(1)) Result = 1; break;
		case 22:
			if (IsGone(0) || IsGone(1) || IsGone(0x10) || IsGone(0x11)) Result = 1;
			if (IsGone(0x12)) Result = 2;
			break;
		case 24: DefaultVictory(); if (IsGone(0x10)) Result = 1; break;
		case 25: DefaultVictory(); if (IsGone(1) || IsGone(2)) Result = 1; break;
		case 28:
			if (Flags32[0x12] && Flags32[0x13] && Flags32[0x14]) Result = 2;
			if (IsGone(0)) Result = 1;
			if (IsGone(1)) { Say(9); Result = 1; }
			break;
		case 29:
			if (IsGone(0x14)) Result = 2;
			if (IsGone(0)) Result = 1;
			if (IsGone(1)) { Say(7); Result = 1; }
			break;
		default:
			DefaultVictory();
			break;
		}
	}

	// ------------------------------------------------------------------ evtB: events
	void FGame::Event(int32 Id, int32 I)
	{
		uint8* F = Flags32;
		switch (Id)
		{
		case 0:
			JoinParty(1); SpawnGroup(3); ScrollTo(5, 8); Redraw(1); Delay(100); WalkScript(7); FlushKeys(); Say(0xb);
			CursorMode = 0; SpawnGroup(7); Redraw(1); Delay(100); WalkScript(8); FlushKeys(); Say(3); ResetFacing();
			break;
		case 1: ScrollTo(0xb, 0x10); SpawnGroupFx(4); FlushKeys(); Redraw(1); WalkScript(3); ResetFacing(); Say(4); break;
		case 2: ScrollTo(0, 0x10); SpawnGroupFx(5); FlushKeys(); Redraw(1); WalkScript(4); ResetFacing(); Say(5); break;
		case 3: ScrollTo(0xb, 0xb); ExactSpawn = 1; SpawnGroup(6); ExactSpawn = 0; Redraw(1); WalkScript(6); ResetFacing(); FlushKeys(); Say(6); break;
		case 4: UB()[0x416] = 1; Say(7); break;
		case 5: SpawnGroup(1); Say(1); break;
		case 6:
			ScrollTo(9, 1); Delay(100); ExactSpawn = 1; SpawnGroup(3); ExactSpawn = 0; WalkScript(0xd); Delay(200); Say(4);
			for (int32 K = 5; K < 0xb; ++K) { U[K].AIArg1 = 0x1a; U[K].AIArg2 = 0xf; }
			break;
		case 7: ScrollTo(0x1b, 5); ExactSpawn = 1; SpawnGroup(2); ExactSpawn = 0; WalkScript(0x2e); ResetFacing(); Say(8); break;
		case 8:
			if (I == 0 && CountItems(0) != 8 && F[0x10] == 0) { AddItem(0, 0x59); Say(0xb); F[0x10] = 1; }
			break;
		case 9:
			if (!IsGone(6)) { SpawnGroup(2); ScrollTo(3, 0); Delay(800); ScrollTo(3, 0x11); Delay(200); Say(4); }
			break;
		case 10: if (F[0x10] == 0) { SetAI(0x10, 0x47, 0); Say(1); F[0x10] = 1; } break;
		case 11: SpawnGroup(2); Say(2); break;
		case 12: if (F[0x10] == 0) { SetAI(0x18, 0x1b, 7); Say(3); F[0x10] = 1; } break;
		case 13:
			Say(6);
			for (int32 K = 0x40; K < 0x4a; ++K) U[K].AIArg1 = 0;
			SetAI(0x40, 0x49, 3); SetAI(0x23, 0x31, 0);
			break;
		case 14: SetAI(0x25, 0x28, 0); SetAI(0xd, 0x18, 0); Say(3); break;
		case 15:
			CursorMode = 0; ExactSpawn = 1; SpawnGroup(2); ExactSpawn = 0; ScrollTo(0xe, 0); WalkScript(0x17); ResetFacing();
			SetAI(7, 0xc, 0); SetAI(0x21, 0x23, 0); Say(4);
			break;
		case 16: SpawnGroup(3); Say(5); break;
		case 17: SetAI(0x30, 0x33, 7); Say(6); WalkScript(0x18); Say(7); break;
		case 18: Say(8); SetAI(0x10, 0x22, 0); break;
		case 19:
		{
			SetAI(7, 0x24, 7); Say(8);
			bool bAny = false;
			for (int32 K = 7; K < 0x25; ++K) if (!IsGone(K)) bAny = true;
			if (bAny) Say(0xb);
			break;
		}
		case 20: Say(1); break;
		case 21: if (!IsGone(8)) Say(2); break;
		case 22: if (!IsGone(8)) { SpawnGroup(1); Say(3); } break;
		case 23:
			SetAI(8, 0x1c, 0); Say(4);
			if (Turn < 0xf)
			{
				SpawnGroup(2); ScrollTo(5, 0x11); WalkScript(0x19); Say(5); ScrollTo(5, 0x11); WalkScript(0x1a); Remove(0x21);
				CursorMode = 1;
			}
			break;
		case 24: Say(3); break;
		case 25:
			if (F[0x10] == 1)
			{
				ExactSpawn = 1; SpawnGroup(2); ExactSpawn = 0; ScrollTo(0x10, 10); WalkScript(0x1e); Say(2); F[0x11] = 1;
			}
			break;
		case 26: if (U[I].Side != 0) { SetAI(9, 0x1b, 0); F[0x10] = 1; } break;
		case 27: ScrollTo(8, 2); Delay(100); SpawnGroup(Turn); Delay(100); break;
		case 28: for (int32 K = 0; K < 0x12; ++K) U[K + 10].AI &= 0x80; break;
		case 29: Say(2); for (int32 K = 0; K < 0x12; ++K) U[K + 10].AI &= 0x80; break;
		case 30:
		{
			for (int32 K = 0xc; K < 0x22; ++K) U[K].AI = 0;
			State[3] = (uint8)(Turn + 1);
			State[6] = (uint8)(Turn + 2);
			uint8* B = UB();
			U[11].Sprite = U[11].Type;                       // stays in the guard's dress
			B[0x375] = 0; B[0x376] = 1; B[0x377] = 6; B[0x378] = 6; B[0x3a1] = 0xff; B[0x3a4] = 0x80;
			B[0x3b0] = 1; B[0x3b1] = 0;
			Say(2); SpawnGroup(1); Say(3); ExpGain = 0; F[0x10] = 2;
			break;
		}
		case 31:
			SpawnGroup(F[0x10]); ++F[0x10];
			ScrollTo(0, 0); Delay(200); ScrollTo(0xc, 0); Delay(200); ScrollTo(0xc, 0xb); Delay(200); ScrollTo(0, 0xb); Delay(200);
			break;
		case 32: SpawnGroup(1); Say(1); break;
		case 33: Say(2); UB()[0x3f4] = 0; UB()[0x444] = 0; break;
		case 34: Say(3); break;
		case 35: ScrollTo(0xc, 5); ExactSpawn = 1; SpawnGroup(2); ExactSpawn = 0; WalkScript(0x2a); ResetFacing(); break;
		case 36: UB()[0x494] = 0x83; break;
		case 37:
			Say(1); ScrollTo(0xf, 0x22); ExactSpawn = 1; SpawnGroup(3); ExactSpawn = 0; WalkScript(0x2b); ResetFacing();
			ScrollTo(0, 0x1a); ExactSpawn = 1; SpawnGroup(4); ExactSpawn = 0; WalkScript(0x2c); ResetFacing(); CursorMode = 1;
			break;
		case 38: SpawnGroup(1); Say(10); break;
		case 39: GiveDrops(I, 1, M(*this, 0x442742)); Say(0xb); break;
		case 40: SpawnGroup(2); ScrollTo(0x11, 0x25); Say(1); break;
		case 41: Say(3); GiveDrops(I, 1, M(*this, 0x442745)); Say(4); break;
		case 42: SpawnGroup(1); Say(6); break;
		case 43: SetAI(0x10, 0x10, 3); break;
		case 44: SetAI(0x1d, 0x3b, 3); break;
		case 45: SetAI(0x10, 0x1f, 3); break;
		case 46: SpawnGroup(1); Say(1); JoinParty(0x1b); break;
		case 47:
			SpawnGroup(Turn / 2); WaitTick(1); ScrollTo(0, 0); WaitTick(8); ScrollTo(0x1c, 0); WaitTick(8);
			ScrollTo(0x1c, 0x20); WaitTick(8); ScrollTo(0, 0x20); WaitTick(8);
			if (Turn == 2) Say(3);
			break;
		case 48: SetAI(0x23, 0x2a, 3); SetAI(0x43, 0x4a, 3); break;
		case 49:
			SpawnGroup(Turn / 2); ScrollTo(0x20, 0x23); WaitTick(8); ScrollTo(0, 0x23); WaitTick(8);
			if (Turn == 3) Say(1);
			break;
		case 50: SpawnGroup(2); ScrollTo(0x10, 0x2a); WaitTick(8); JoinParty(0x14); Say(2); break;
		case 51: GiveDrops(I, 1, M(*this, 0x442748)); Say(3); break;
		case 52: SpawnFlash(2, 0xb, (Turn - 0xe) * 2); SpawnFlash(0x1a, 0xb, (Turn - 0xe) * 2 + 1); break;
		case 53: Say(5); KillFrom(0x12); break;
		case 54:
			SpawnGroup(Turn); ScrollTo(0, 4); Delay(400); ScrollTo(0, 0x16); Delay(400); ScrollTo(0x1a, 0x18); Delay(400);
			ScrollTo(0x1a, 2); Delay(400);
			break;
		case 55:
			if (I == 0 && F[0] == 0)
			{
				Say(0);
				ScriptedDuel(0x11, 0);
				DeathCheck();
				if (IsGone(0x11))
				{
					F[0] = 1;
					ApplyOpenedChests();
					Redraw(1);
					GiveDrops(0, 1, M(*this, 0x44274b));
				}
			}
			ExpGain = 0;
			break;
		case 56: ScrollTo(6, 0x28); SpawnGroup(1); WalkScript(0x4a); Say(5); ResetFacing(); break;
		case 57: SpawnGroup(Turn); ScrollTo(9, 0); Delay(400); break;
		case 58:
		{
			FlushKeys();
			PortraitOpen(U[I].Type);
			if (CountItems(I) == 8)
			{
				PortraitText(0x1e0, 0);
				Face(0);
				WaitTalk(false);
				PortraitClose();
			}
			else
			{
				const FCell C = CellInfo(CurX, CurY);
				const uint8 Item = Data.Exe.U8(0x44274e + C.Index);
				TextArg1 = Item + 0xb5;
				PortraitText(0x1a6, 0);
				Face(0);
				WaitTalk(false);
				AddItem(I, Item);
				PortraitClose();
				for (int32 K = 0; K < 5; ++K) F[K] = 1;
				ApplyOpenedChests();
			}
			break;
		}
		case 59: if (U[I].Side != 0) SetAI(0x27, 0x2c, 0); break;
		case 60: if (U[I].Side != 0) { SetAI(0x17, 0x18, 0); SetAI(0x35, 0x38, 0); } break;
		case 61:
		{
			if (F[0xc] != 0) break;
			PortraitOpen(U[I].Type);
			const int32 S2 = FindItemSlot(I, 0xd0);
			if (S2 == -1)
			{
				Write(TextBank, 2, 95, 119);
				Face(0);
				WaitTalk(false);
				PortraitClose();
				break;
			}
			RemoveItem(I, S2);
			Write(TextBank, 3, 95, 119);
			WaitTalk(false);
			PortraitClose();
			// the eyes of the machine soldier light up; the pictures are made for this place of the window, (36, 151)
			{
				FUiItem& Lamp = Layer(true).Add(FUiItem::Frame, 32 - 24 * CurSX, 147 - 24 * CurSY, 0x2d);
				UI.Layers.Last().bOnMap = true;
				for (; Lamp.B < 0x3b; ++Lamp.B) { Touch(); WaitTick(2); }
				UI.Layers.Pop();
			}
			F[0xc] = 1;
			ApplyOpenedChests();
			SpawnGroup(1);
			JoinParty(0x1f);
			Say(4);
			break;
		}
		case 62: if (F[0x11] == 0) { State[3] = (uint8)(Turn + 1); F[0x11] = 1; } break;
		case 63: SpawnFlash(3, 0x1b, 1); SpawnFlash(0xf, 0x1b, 2); break;
		case 64:
			if (F[0x10] == 1) { Say(1); SpawnFlash(9, 0x2c, 3); SpawnFlash(0, 9, 4); SpawnFlash(0x11, 9, 5); CursorMode = 1; }
			else if (F[0x10] == 2) { Say(2); KillFrom(0x10); }
			++F[0x10];
			break;
		case 65: if (F[0x10] == 0) { State[3] = (uint8)Turn; F[0x10] = 1; } break;
		case 66: Say(3); SpawnFlash(0x11, 0x12, 1); Say(6); break;
		case 67: State[6] = (uint8)Turn; break;
		case 68: Say(4); SpawnFlash(0xe, 7, 2); Say(6); F[0x12] = 1; break;
		case 69: if (U[I].Side != 0 && F[0x11] == 0 && F[0x12] != 0) { State[9] = (uint8)Turn; F[0x11] = 1; } break;
		case 70: SetAI(0x29, 0x2d, 0); Say(5); SpawnFlash(8, 7, 3); SpawnFlash(4, 7, 4); SpawnFlash(0, 7, 5); Say(6); break;
		case 71: if (F[0x13] != 0) { Say(2); KillFrom(0x14); } ++F[0x13]; break;
		case 72: SpawnFlash(4, 0x23, 2); SpawnFlash(0xe, 0x23, 3); CursorMode = 1; break;
		case 73: F[0x12] = 1; break;
		case 74:
			SpawnFlash(10, 0x1d, F[0x10]);
			if (F[0x10] != 7) State[3] = (uint8)(Turn + 1);
			++F[0x10];
			break;
		case 75:
		{
			FUnit& W = U[I];
			if (W.Side != 0 && F[0x11] == 0)
			{
				if (W.Id != 9)
				{
					PortraitOpen(W.Type);
					Write(TextBank, 0, 95, 119);
					Face(0);
					WaitTalk(false);
					PortraitClose();
					break;
				}
				Say(1);
				F[0x11] = 1;
				State[6] = (uint8)(Turn + 1);
				F[0x10] = 4;
				State[3] = (uint8)Turn;
			}
			break;
		}
		case 76:
			if (F[0x11] != 4) { MarkActed(1); ++F[0x11]; State[6] = (uint8)(Turn + 1); break; }
			Say(2); SpawnGroup(1); F[0x15] = (uint8)(NU - 3); State[9] = (uint8)Turn;
			ScreenFlash(); Delay(400); ScreenFlash(); Delay(400);
			for (int32 K = 3; K < 7; ++K) { ScreenFlash(); Say(K); }
			break;
		case 77: F[0x13] = 1; break;
		case 78: F[0x14] = 1; break;
		case 79:
		{
			State[9] = (uint8)(Turn + 1);
			const int32 R = Rand();
			MarkActed(R % 3 + F[0x15]);
			MarkActed((R + 1) % 3 + F[0x15]);
			break;
		}
		case 80: SetAI(0x14, 0x14, 0xb); break;
		case 81: ++F[0x10]; State[3] = (uint8)(Turn + 1); break;
		case 82:
		{
			ScrollTo(0x10, 1);
			Say(F[0x10] + 2);
			CursorMode = 0;
			ScrollTo(0x10, 0xe);
			WarpIn(0x18 - F[0x10], 0x16, 0x12);
			if (F[0x10] == 4) SetAI(0x14, 0x14, 0xb);
			else
			{
				SpawnGroup(F[0x10]);
				const int32 K = 0x18 - F[0x10];
				SetAI(K, K, 0);
				WarpIn(F[0x10] * 2 + 0x19, 0x15, 0x12);
				WarpIn(F[0x10] * 2 + 0x1a, 0x17, 0x12);
			}
			CursorMode = 1;
			break;
		}
		case 83: Say(8); KillFrom(0x14); break;
		case 84: SetAI(0x10, NU - 1, 0); break;
		default: break;
		}
	}
}
