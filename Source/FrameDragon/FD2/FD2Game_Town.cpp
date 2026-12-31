// Title flow and the between-stage town (HQ, shops, church, roster selection).
#include "FD2Game.h"

namespace FD2
{
	// ------------------------------------------------------------------ cut-scenes
	void FGame::PlayAfm(int32 Index, int32 MsPerFrame, int32 Pal, bool bSkippable)
	{
		FlushKeys();
		const TArray<uint8> D = Data.Ani.Entry(Index);
		const int32 Frames = D.Num() > 0xa7 ? (D[0xa5] | (D[0xa6] << 8)) : 0;
		UI.Main = EPanel::Cinema;
		UI.Cinema.Afm = Index;
		UI.Cinema.Pal = Pal;
		for (int32 F = 0; F < Frames; ++F)
		{
			UI.Cinema.Frame = F;
			Touch();
			if (Index == 1 && F == 0) Sfx(0x4e, 0);
			Delay(MsPerFrame);
			if (bCineSkipped || (bSkippable && KeyHit())) break;
			FlushKeys();
		}
		if (Index == 1) Sfx(0x4e, -1);
	}

	void FGame::Intro()
	{
		FCinemaUI& C = UI.Cinema;
		C = FCinemaUI();
		C.bSkipHint = bCineSkippable = bMaySkip;
		bCineSkipped = false;
		UI.Main = EPanel::Cinema;
		auto Film = [&](int32 Ani, int32 Ms, int32 Pal, bool bSkippable = false)
		{
			Shade(0.f);
			C.bLightning = false;
			PlayAfm(Ani, Ms, Pal, bSkippable);
			FadeOut();
			C.Afm = -1;
		};
		auto Still = [&](int32 Pic, int32 Pal)
		{
			FadeOut();
			C.bLightning = false;
			C.Picture = Pic;
			C.PicPal = Pal;
			FadeIn();
			WaitTick(7);
			FadeOut();
			C.Picture = -1;
			FadeIn();
		};
		C.Picture = 0x4a;
		C.PicPal = 0x4c;
		FadeIn();
		WaitTick(31);
		FadeOut();
		C.Picture = -1;
		Film(3, 0x5a, 99, true);
		int32 Flashes = 0, Since = 12;
		for (int32 Row = 0x217; Row >= 0 && !bCineSkipped; --Row)
		{
			C.ScrollRow = Row;
			Touch();
			switch (Row)
			{
			case 0x217: FadeIn(); break;
			case 0x1c2: Still(100, 99); break;
			case 0x14a: FadeOut(); Film(4, 0x5a, 99); Film(5, 0x32, 0); FadeIn(); break;
			case 0xd2: FadeOut(); Film(6, 0x5a, 99); Film(7, 0x32, 0); FadeIn(); break;
			case 0x6e: FadeOut(); Film(8, 0x5a, 99); FadeIn(); break;
			case 0x19: Film(0, 0xf, 0); FadeIn(); break;
			case 10: Still(0x4b, 0x4c); break;
			default: break;
			}
			if (Flashes < 15 && Row == Data.Exe.S32(0x44204e + Flashes * 4))
			{
				++Flashes;
				Since = 0;
				Sfx(0x4d, 0);
				C.bLightning = true;
			}
			if (Since++ == 11) C.bLightning = false;
			Touch();
			Delay(30);
			if (Row == 0) Delay(1000);
			if (KeyHit()) break;
		}
		C.bSkipHint = bCineSkippable = bCineSkipped = false;   // the end of it plays in full
		for (int32 K = 0; K <= 40; ++K)
		{
			UI.Flash = FLinearColor::FromSRGBColor(FColor(255, 0, 0)).CopyWithNewOpacity(K / 40.f);
			Touch();
			Delay(8);
		}
		Delay(100);
		FlushKeys();
		C = FCinemaUI();
	}

	int32 FGame::Title()
	{
		if (!Host.SkipIntro()) Intro();
		// the title picture comes out of ANI 1 and white (palette FDOTHER[8])
		Shade(0.f);
		UI.Flash = FLinearColor::Transparent;
		PlayAfm(1, 0xf, 8, true);
		Sfx(0x4d, 3, true);
		UI.Cinema = FCinemaUI();
		UI.Main = EPanel::Title;
		UI.TitleMenu.Reset();
		for (int32 K = 40; K >= 0; --K)
		{
			UI.Flash = FLinearColor::FromSRGBColor(FColor(227, 243, 255)).CopyWithNewOpacity(K / 40.f);
			Touch();
			Delay(8);
		}
		FlushKeys();
		int32 Count = 1;
		TArray<uint8> Buf;
		if (ReadSaveFile(Buf))
		{
			Count = 2;
			int32 Stored = 0;
			FMemory::Memcpy(&Stored, &Buf[0x59c7], 4);
			if (Checksum(Buf.GetData(), SaveSize) == Stored && HasBattle(Buf)) Count = 3;
		}
		UI.TitleMenu.Add(T(EStr::NewGame));
		if (Count > 1) UI.TitleMenu.Add(T(EStr::ContinueChapter));
		if (Count > 2) UI.TitleMenu.Add(T(EStr::LoadBattle));
		UI.TitleMenu.Add(FString());
		auto Relabel = [&]()
		{
			UI.TitleMenu[0] = T(EStr::NewGame);
			if (Count > 1) UI.TitleMenu[1] = T(EStr::ContinueChapter);
			if (Count > 2) UI.TitleMenu[2] = T(EStr::LoadBattle);
			UI.TitleMenu[Count] = FString::Printf(TEXT("%s : %s"), T(EStr::Language), LangName(Data.Language()));
		};
		Relabel();
		UI.TitleSel = 0;
		Touch();
		int32 Sel = 0;
		while (true)
		{
			const uint8 Sc = WaitKey(EWait::Title, []() {});
			if (Sc == SC_Up) { Sfx(0x4d, 2); Sel = (Sel == 0) ? Count : Sel - 1; }
			else if (Sc == SC_Down) { Sfx(0x4d, 2); Sel = (Sel == Count) ? 0 : Sel + 1; }
			else if (Sc == SC_Enter || Sc == SC_Space)
			{
				Sfx(0x4d, 1);
				if (Sel < Count) break;
				Host.SetLanguage((ELang)(((int32)Data.Language() + 1) % (int32)ELang::Count));
			}
			Relabel();
			UI.TitleSel = Sel;
			Touch();
		}
		for (int32 K = 0; K < 8; ++K)
		{
			UI.TitleSel = K & 1 ? Sel : -1;
			Touch();
			Delay(80);
		}
		FadeOut();
		Sfx(0x4d, -1);
		UI.Main = EPanel::None;
		UI.TitleMenu.Reset();
		Touch();
		return Sel;
	}

	int32 FGame::TitleFlow()
	{
		const int32 R = Title();
		if (R == 0)
		{
			Stage = 0;
			NumRoster = 0;
			Gold = 0;
			PanelEnabled = 0;
			StageIntro(0);
			Music(Data.Exe.U8(0x441e63 + Stage));
			PanelEnabled = 1;
			FlushKeys();
			return 0;
		}
		if (R == 1)
		{
			TArray<uint8> Buf;
			OpenSave(Buf);
			Map.Empty();                                     // the slots on a black screen
			U = nullptr;
			RoomBank = 0xd;
			Shade(0.f);
			MenuSel = 0;
			int32 K;
			do
			{
				K = SaveSlotPick(Buf, false);
				const uint8* P = &Buf[0x312b + MenuSel * 0xa28];
				if (K == 1 && P[0xa00] == 0xff) K = 0;
				if (K == 1) TakeSlot(P);
			} while (K == 0);
			U = BattleUnits;
			if (K == 1)
			{
				PanelEnabled = 0;
				K = InterStage();
				if (K == 0)
				{
					StageIntro(Stage);
					Music(Data.Exe.U8(0x441e63 + Stage));
				}
				PanelEnabled = 1;
			}
			FlushKeys();
			return K;
		}
		Music(-1);
		if (!LoadBattle()) return -1;
		Music(Data.Exe.U8(0x441e63 + Stage));
		return 0;
	}

	// ------------------------------------------------------------------ saved chapters
	void FGame::OpenSave(TArray<uint8>& Buf)
	{
		if (!ReadSaveFile(Buf)) Buf.Init(0xff, SaveSize);
	}

	void FGame::TakeSlot(const uint8* P)
	{
		FMemory::Memcpy(RosterUnits, P, 0xa00);
		Stage = P[0xa00];
		NumRoster = P[0xa01];
		FMemory::Memcpy(&Gold, P + 0xa02, 4);
		TerrainPanel = P[0xa06];
		QuickBattle = P[0xa07];
		MusicOn = P[0xa08];
		SfxOn = P[0xa09];
	}

	int32 FGame::SaveSlotPick(const TArray<uint8>& Buf, bool bTalk)
	{
		BoxLayer = UI.Layers.Num();
		Layer().Pic(0x10, 5, 112, RoomBank);
		Layer();
		auto Fill = [&]()
		{
			FUiLayer& L = UI.Layers.Last();
			L.Items.Reset();
			for (int32 K = 0; K < 4; ++K)
			{
				const int32 Y = 119 + 19 * K, S = Buf[0x312b + K * 0xa28 + 0xa00];
				const uint8 Colour = K == MenuSel ? 0xc9 : 0xcd;
				TextNum = K + 1;
				L.Text(ResolveTokens(SysText(0x225)), 10, Y, Colour, 28);
				if (S == 0xff) { L.Text(SysText(0x202), 88, Y, Colour); continue; }
				L.Text(SysText(S + 0x202), 40, Y, Colour, 88);
				L.Text(SysText(S + 0x226), 130, Y, Colour, 180);
			}
		};
		Fill();
		Sfx(0, 5);
		BoxIn();
		int32 R = 0;
		while (R == 0)
		{
			const uint8 K = bTalk ? WaitTalk(false) : WaitKey(EWait::Slots, []() {});
			if (K == SC_Enter || K == SC_Space) R = 1;
			else if (K == SC_Esc) R = -1;
			else if ((K == SC_Down && MenuSel != 3) || (K == SC_Up && MenuSel != 0))
			{
				Sfx(0, 7);
				MenuSel += K == SC_Down ? 1 : -1;
				Fill();
			}
		}
		PortraitClose();
		return R;
	}

	void FGame::SaveChapter(bool bTalk)
	{
		TArray<uint8> Buf;
		OpenSave(Buf);
		MenuSel = 0;
		while (SaveSlotPick(Buf, bTalk) != -1)
		{
			uint8* P = &Buf[0x312b + MenuSel * 0xa28];
			FMemory::Memcpy(P, RosterUnits, 0xa00);
			P[0xa00] = (uint8)Stage;
			P[0xa01] = (uint8)NumRoster;
			FMemory::Memcpy(P + 0xa02, &Gold, 4);
			P[0xa06] = TerrainPanel;
			P[0xa07] = QuickBattle;
			P[0xa08] = MusicOn;
			P[0xa09] = SfxOn;
			if (!WriteSaveFile(Buf)) OpenSave(Buf);
			else if (HasTown(Stage)) KeeperTell(0x294, false);
		}
	}

	void FGame::LoadChapter()
	{
		TArray<uint8> Buf;
		OpenSave(Buf);
		MenuSel = 0;
		while (SaveSlotPick(Buf, true) != -1)
		{
			const uint8* P = &Buf[0x312b + MenuSel * 0xa28];
			if (P[0xa00] == 0xff) continue;
			if (!HasTown(P[0xa00])) { KeeperTell(0x1df, false); continue; }
			TakeSlot(P);
			TownTable = Data.Town(Stage);
			KeeperTell(0x1de, false);
			return;
		}
	}

	// ------------------------------------------------------------------ between stages
	bool FGame::Ask(int32 Index, int32 X)
	{
		PortraitOpen(0x4b);
		Write(0, Index, X, 119);
		Face(0);
		const int32 R = YesNo();
		YesNoClose();
		PortraitClose();
		return R != -1 && MenuSel == 0;
	}

	int32 FGame::InterStage()
	{
		const bool bTown = HasTown(Stage);
		if (bTown) FadeOut();
		Map.Empty();
		U = nullptr;
		UI.Layers.Reset();
		UI.Panel.Items.Reset();
		int32 R = 0;
		if (bTown)
		{
			TownTable = Data.Town(Stage);
			Music(10);
			TownSpot = 0;
			Layer(true);
			TownPicture();
			FadeIn();
			FlushKeys();
			int32 Song = 0;
			const int32 Last = bMaySkip ? 5 : 4;   // remake (user 12-31): the arrows reach the secret shop too, every town has one; a recorded game keeps the original's round
			do
			{
				TownPicture();
				int32 Since = Tick();
				const uint8 K = WaitKey(EWait::Town, [&]()
				{
					if (Tick() - Since < 4) return;
					Since = Tick();
					TownStep = (TownStep + 1) % 4;
					TownPicture();
				});
				if (K == SC_G) { Song = (Song + 1) % 10; Music(Song); }
				else if (K == SC_Right) { Sfx(0, 0); TownSpot = TownSpot ? TownSpot - 1 : Last; }
				else if (K == SC_Left) { Sfx(0, 0); TownSpot = TownSpot < Last ? TownSpot + 1 : 0; }
				else if (K == TownTable[2] && TownSpot == TownTable[1]) TownSpot = 5;
				if (K == SC_Enter || K == SC_Space)
				{
					if (TownSpot != 2) Sfx(0, 1, false, 3);
					R = TownEnter();
				}
			} while (R == 0);
			R = TownSpot != 2;
		}
		else
		{
			Shade(0.f);
			if (Ask(0x19a, 100))
			{
				RoomBank = 0xd;
				SaveChapter(false);
			}
			U = RosterUnits;
			while (!RosterSelect()) {}
		}
		Shade(1.f);
		UI.Layers.Reset();
		RoomLayer = FaceLayer = -1;
		U = BattleUnits;
		Touch();
		return R;
	}

	void FGame::TownPicture()
	{
		static const int32 Pics[3] = { 0xb, 0x3d, 0x3e };
		const int32 At = TownTable[0] * 6 + TownSpot;
		FUiLayer& L = UI.Layers[0];
		L.Items.Reset();
		L.Pic(-1, 4, 4, Pics[TownTable[0]]);
		L.Pic(-1, 248, 166, 10);
		L.Text(SysText(0x1ef + TownSpot), 256, 172, 0xcd, 48).B = 0x4a;
		L.Add(FUiItem::Unit, 4 + Data.Exe.U8(0x442363 + At), 4 + Data.Exe.U8(0x442375 + At), RosterUnits[0].Type, (TownStep == 3 ? 1 : TownStep) + 1).bShadow = true;
		Touch();
	}

	void FGame::TownZoom(int32 I)
	{
		const int32 At = TownTable[0] * 6 + TownSpot;
		UI.Zoom.X = (Data.Exe.U8(0x442363 + At) - 150) * I / 10 * 0x80 + 0x5000;
		UI.Zoom.Y = (Data.Exe.U8(0x442375 + At) - 100) * I / 10 * 0x80 + 0x3200;
		UI.Zoom.Step = 0x80 - 9 * I;
		Shade(I * 4 / 63.f);
		Picture();
	}

	int32 FGame::TownEnter()
	{
		Music(-1);
		if (TownSpot == 2)
		{
			if (!Ask(0x201)) return 0;
			if (NumRoster > (Stage < 0x1b ? 0x10 : 0x14))
			{
				U = RosterUnits;
				const bool bOk = RosterSelect();
				U = nullptr;
				if (!bOk) return 0;
			}
		}
		const int32 Step = TownStep;
		for (int32 I = 1; I < 11; ++I) TownZoom(I);
		UI.Layers.Reset();
		UI.Zoom = FUIState::FZoom();
		Shade(1.f);
		Touch();
		if (TownSpot == 2) return 1;
		U = RosterUnits;
		int32 R = 0;
		if (TownSpot == 0) { Music(0xd); R = HQ(); }
		else if (TownSpot == 4) { Music(0xb); Church(); }
		else { Music(TownSpot == 3 ? 0xf : 0xe); Shop(); }
		if (R == 0)
		{
			// the room without anybody, then back out of the house
			UI.Layers.SetNum(1);
			UI.Layers[0].Items.SetNum(1);
			Touch();
			Delay(200);
			FadeOut();
			UI.Layers.Reset();
			RoomLayer = FaceLayer = -1;
			Layer(true);
			{
				TGuardValue<int32> As(TownStep, Step);
				TownPicture();
			}
			for (int32 I = 10; I >= 0; --I) TownZoom(I);
		}
		Music(10);
		U = nullptr;
		return R;
	}

	// ------------------------------------------------------------------ rooms: who keeps them, the purse, the four icons
	void FGame::RoomOpen(int32 Bank, int32 Msg, bool bMoney)
	{
		RoomBank = Bank;
		RoomLayer = UI.Layers.Num();
		Keeper = Data.Exe.U8(0x442387 + TownSpot);
		Layer().Pic(0, 0, 0, Bank);
		Layer();                                             // the purse
		FadeIn();
		Delay(200);
		PortraitOpen(Keeper);
		if (bMoney) Money();
		Write(0, Msg, 12, 119);
		Face(0);
	}

	void FGame::KeeperSay(int32 Msg, bool bStill)
	{
		PortraitOpen(Keeper);
		Write(0, Msg, 12, 119);
		if (bStill) Face(0);
	}

	void FGame::KeeperTell(int32 Msg, bool bArrow)
	{
		KeeperSay(Msg);
		WaitTalk(bArrow);
		PortraitClose();
	}

	bool FGame::KeeperAsk(int32 Msg, bool bStill)
	{
		KeeperSay(Msg, bStill);
		const int32 R = YesNo();
		YesNoClose();
		return R != -1 && MenuSel == 0;
	}

	void FGame::Money()
	{
		FUiLayer& L = UI.Layers[RoomLayer + 1];
		L.Items.Reset();
		L.Pic(1, 5, 95, RoomBank);
		L.Number(Gold, 8, 16, 99, 0x1f);
	}

	void FGame::MoneyRoll(int32 Amount)
	{
		auto Split = [](int32 V, int32* Out) { for (int32 K = 7; K >= 0; --K, V /= 10) Out[K] = V % 10; };
		int32 Old[8], New[8];
		Split(Gold, Old);
		Gold += Amount;
		Split(Gold, New);
		while (FMemory::Memcmp(Old, New, sizeof(Old)) != 0)
		{
			for (int32 S = 1; S < 10; ++S)
			{
				for (int32 K = 0; K < 8; ++K)
				{
					if (Old[K] == New[K]) continue;
					FUiItem& I = UI.Layers[RoomLayer + 1].Items[8 - K];
					I.A = RoomBank;
					I.B = 2;
					I.Y = 98;
					I.H = 9;
					I.Row = Amount > 0 ? Old[K] * 9 + S : (Old[K] ? Old[K] : 10) * 9 - S;
				}
				Delay(10);
			}
			for (int32 K = 0; K < 8; ++K) if (Old[K] != New[K]) Old[K] = (Old[K] + (Amount > 0 ? 1 : 9)) % 10;
		}
	}

	void FGame::SaleFx()
	{
		FUiLayer& L = UI.Layers[RoomLayer];
		auto Pieces = [&](int32 N, int32 X, int32 Y, int32 Ticks)
		{
			for (int32 K = 0; K < N; ++K) { L.Pic(0x17 + K, X, Y, RoomBank); WaitTick(Ticks); }
		};
		if (TownSpot == 1) Pieces(5, 169, 45, 2);
		else if (TownSpot == 3) { WaitTick(1); Pieces(1, 148, 39, 8); }
		else if (TownSpot == 5) Pieces(7, 131, 28, 2);
		else if (TownSpot == 4)
		{
			Face(3);
			WaitTick(2);
			Pieces(9, 147, 32, 2);
			for (int32 K = 0; K < 0x40; K += 2) { Shade(-K / 63.f); Delay(4); }
			WaitTick(10);
			for (int32 K = 0x3e; K >= 0; K -= 2) { Shade(-K / 63.f); Delay(4); }
			WaitTick(5);
		}
		if (TownSpot != 5) Face(0);
		FlushKeys();
	}

	uint8 FGame::WaitShop(TFunctionRef<void()> Draw)
	{
		int32 Since = Tick(), Blink = Rand() % 0x32 + 8;
		bool bShut = false;
		TownStep = 2;
		Draw();
		return WaitKey(EWait::Shop, [&]()
		{
			if (Tick() - Since < 2) return;
			Since = Tick();
			TownStep = (TownStep + 1) % 4;
			if (TownStep & 1) FigStep = (FigStep + 1) % 4;
			Draw();
			if (bShut)
			{
				Face(0);
				Blink = Rand() % 0x1e + 2;
				bShut = false;
			}
			else if (Blink-- == 0)
			{
				Face(3);
				bShut = true;
			}
		});
	}

	bool FGame::RoomMenu(int32& Sel)
	{
		FUiLayer& L = Layer();
		FUiItem& Back = L.Add(FUiItem::Fill, 201, 169);
		Back.W = 104;
		Back.H = 20;
		Back.Colour = 0x4a;
		for (int32 K = 0; K < 4; ++K) L.Pic(3 + 2 * K, 0, 169, RoomBank, true);
		auto Spread = [&](int32 N)
		{
			static const int32 Off[4] = { -39, -13, 13, 39 };
			for (int32 K = 0; K < 4; ++K)
			{
				L.Items[1 + K].X = 240 + Off[K] / N;
				L.Items[1 + K].B = 3 + 2 * K;
			}
			Picture();
		};
		MenuSel = Sel;
		for (int32 N = 4; N > 0; --N) Spread(N);
		int32 R = 0;
		while (R == 0)
		{
			const uint8 K = WaitShop([&]() { for (int32 S = 0; S < 4; ++S) L.Items[1 + S].B = 3 + 2 * S + (S == MenuSel ? TownStep / 2 : 0); });
			if (K == SC_Enter || K == SC_Space) R = 1;
			else if (K == SC_Esc) R = -1;
			else if (K == SC_Left || K == SC_Right)
			{
				Sfx(0, 0);
				MenuSel = (MenuSel + (K == SC_Left ? 3 : 1)) % 4;
			}
		}
		if (R == 1) Sel = MenuSel;
		for (int32 N = 1; N < 5; ++N) Spread(N);
		L.Items.SetNum(1);
		Picture();
		PortraitClose();
		return R == 1;
	}

	// ------------------------------------------------------------------ lists
	bool FGame::PickList(int32 N, int32 Cols, bool bSound, FEntry Entry)
	{
		const int32 Page = Cols * 3;
		BoxLayer = UI.Layers.Num();
		Layer().Pic(0x10, 5, 112, RoomBank);
		Layer();
		auto Fill = [&]()
		{
			FUiLayer& L = UI.Layers.Last();
			L.Items.Reset();
			for (int32 K = 0; K < Page && ListTop + K < N; ++K) Entry(L, ListTop + K, K % Cols, K / Cols * 26, ListTop + K == MenuSel ? 0xc9 : 0xcd);
		};
		Fill();
		BoxIn();
		int32 R = 0;
		while (R == 0)
		{
			const uint8 K = WaitShop([&]()
			{
				FUiLayer& P = UI.Layers[BoxLayer];
				P.Items.SetNum(1);
				P.Pic(ListTop ? 0xb + TownStep / 2 : 0x11, 298, 120, RoomBank);
				P.Pic(ListTop + Page < ListCount ? 0xd + TownStep / 2 : 0x11, 298, 181, RoomBank);
				Fill();
			});
			int32 To = MenuSel;
			if (K == SC_Enter || K == SC_Space) R = 1;
			else if (K == SC_Esc) R = -1;
			else if (K == SC_Up) To -= Cols;
			else if (K == SC_Down) To += Cols;
			else if (K == SC_Left && Cols > 1) --To;
			else if (K == SC_Right && Cols > 1) ++To;
			if (To == MenuSel || To < 0 || To >= N) continue;
			if (bSound) Sfx(0, 0);
			MenuSel = To;
			if (const int32 Way = To < ListTop ? -1 : To >= ListTop + Page ? 1 : 0)
			{
				ListTop += Way * Cols;
				FUiLayer& L = UI.Layers.Last();
				L.Clip = FIntRect(10, 115, 294, 195);
				for (int32 S = 1; S < 4; ++S) { L.Y = -6 * S * Way; Delay(10); }
				L.Clip = FUiLayer().Clip;
				L.Y = 0;
			}
			Fill();
		}
		PortraitClose();
		return R == 1;
	}

	void FGame::ListFigure(FUiLayer& L, int32 X, int32 DY, uint8 Type)
	{
		L.Add(FUiItem::Unit, X, 117 + DY, Type, (FigStep == 3 ? 1 : FigStep) + 1);
	}

	bool FGame::PickMember()
	{
		MenuSel = ListTop = 0;
		return PickList(NumRoster, 2, true, [&](FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)
		{
			ListFigure(L, 14 + 132 * Col, DY, U[I].Type);
			L.Text(UnitName(U[I]), 40 + 132 * Col, 121 + DY, Colour, 104);
		});
	}

	bool FGame::PickPriced(const TArray<uint8>& Items, bool bSell)
	{
		return PickList(Items.Num(), 2, true, [&](FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)
		{
			const uint8* D = Data.Item(Items[I]);
			const int32 X = 10 + 148 * Col, Price = Data.Price(Items[I]);
			L.Pic(D[0] < 0x15 ? 0x3b : D[0] < 0x20 ? 0x3c : 0x3d, X, 119 + DY).Thing = Items[I];
			L.Text(ItemName(Items[I]), X + 28, 122 + DY, Colour, 64);
			ItemValue(L, D, X + 95, 121 + DY, true);
			L.Pic(0xf, X + 95, 131 + DY, RoomBank);
			L.Number(bSell ? Price * 3 >> 2 : Price, 5, X + 104, 131 + DY, 0x77);
		});
	}

	bool FGame::PickBuyer(const TArray<uint8>& Who, int32 Item)
	{
		MenuSel = ListTop = 0;
		return PickList(Who.Num(), 1, true, [&](FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)
		{
			const FUnit& W = U[Who[I]];
			const uint8* D = Data.Item(Item);
			const int32 Now[4] = { (uint16)W.AP, (uint16)W.DP, (uint16)W.HIT, (uint16)W.EV };
			int32 New[4] = { W.APBase, W.DPBase, W.DXBase, W.DXBase };
			auto Wear = [&](const uint8* It)
			{
				static const int32 At[4] = { 1, 5, 3, 7 };
				for (int32 V = 0; V < 4; ++V) New[V] += (int16)(It[At[V]] | It[At[V] + 1] << 8);
			};
			Wear(D);
			for (const auto& S : W.Slot)
			{
				const uint8* It = Data.Item(S.Item);
				if ((S.Flag & Slot_Equipped) && (D[0] < 0x15) == (It[0] > 0x14)) Wear(It);
			}
			ListFigure(L, 14, DY, W.Type);
			L.Text(UnitName(W), 40, 121 + DY, Colour, 80);
			for (int32 V = 0; V < 4; ++V)
			{
				const int32 X = V < 2 ? 122 : 196, Y = 120 + DY + V % 2 * 9, Far = V < 2 ? 15 : 18;
				const int32 Base = Now[V] == New[V] ? 0x1f : Now[V] < New[V] ? 0x2a : 0x77;
				L.Pic(0x12 + V, X, Y, RoomBank);
				L.Number(Now[V], 3, X + Far, Y, Base);
				L.Pic(0x16, X + Far + 20, Y + 1, RoomBank);
				L.Number(New[V], 3, X + Far + 28, Y, Base);
			}
		});
	}

	TArray<uint8> FGame::ItemsOf(int32 I) const
	{
		TArray<uint8> Out;
		for (const auto& S : U[I].Slot) if (!(S.Flag & Slot_Empty)) Out.Add(S.Item);
		return Out;
	}

	// ------------------------------------------------------------------ headquarters
	void FGame::ViewMembers()
	{
		ListCount = NumRoster;
		while (PickMember()) ViewStatus(MenuSel);
	}

	int32 FGame::HQ()
	{
		RoomOpen(0xd, 0x249, false);
		int32 Sel = 0;
		while (RoomMenu(Sel))
		{
			if (Sel == 0) ViewMembers();
			else if (Sel == 1) SaveChapter(true);
			else if (Sel == 2) LoadChapter();
			else
			{
				const bool bEnd = KeeperAsk(0x19f);
				if (bEnd) { Write(0, 0x1a0, 12, 138); Delay(200); }
				PortraitClose();
				if (bEnd) return 1;
			}
			KeeperSay(0x24a);
		}
		return 0;
	}

	// ------------------------------------------------------------------ shops
	void FGame::Shop()
	{
		const bool bArms = TownSpot == 1;
		RoomOpen(TownSpot == 3 ? 0x1d : TownSpot == 5 ? 0x3f : 0xc, bArms ? 0x1f5 : 0x1b8, true);
		BuySel = BuyTop = 0;
		TArray<uint8> Items;
		const int32 First = bArms ? 3 : TownSpot == 3 ? 0xf : 0x17;
		for (int32 K = 0; K < (bArms ? 12 : 8) && TownTable[First + K] != 0xff; ++K) Items.Add(TownTable[First + K]);
		int32 Sel = 0;
		while (RoomMenu(Sel))
		{
			ListCount = Items.Num();
			if (Sel == 0) ShopBuy(Items);
			else if (Sel == 1) ShopSell();
			else if (Sel == 2) ShopEquip();
			else ShopGive();
			KeeperSay(bArms ? 0x1f7 : 0x1b8);
		}
	}

	void FGame::ShopBuy(const TArray<uint8>& Items)
	{
		while (true)
		{
			MenuSel = BuySel;
			ListTop = BuyTop;
			const bool bPicked = PickPriced(Items, false);
			BuySel = MenuSel;
			BuyTop = ListTop;
			if (!bPicked) return;
			const uint8 Item = Items[BuySel];
			const bool bGear = Data.Item(Item)[0] < 0x20;
			const int32 Count = ListCount;
			TextArg1 = Item + 0xb5;
			TextNum = Data.Price(Item);
			TArray<uint8> Who;
			for (int32 I = 0; I < NumRoster; ++I) if (!bGear || CanEquip(I, Item)) Who.Add((uint8)I);
			if (Who.Num() == 0) { KeeperTell(SpotText(0x442440), true); continue; }
			ListCount = Who.Num();
			if (!KeeperAsk(SpotText(0x442428))) { PortraitClose(); continue; }
			if (Gold < TextNum)
			{
				Write(0, SpotText(0x442434), 12, 157);
				Face(0);
				WaitTalk(true);
				PortraitClose();
				continue;
			}
			PortraitClose();
			if (!bGear) ListCount = NumRoster;
			const bool bWho = bGear ? PickBuyer(Who, Item) : PickMember();
			ListCount = Count;
			if (!bWho) continue;
			const int32 I = Who[MenuSel];
			if (CountItems(I) == 8)
			{
				TextArg1 = U[I].Type + 1;
				KeeperTell(SpotText(0x44238d), true);
				continue;
			}
			AddItem(I, Item);
			if (bGear)
			{
				if (KeeperAsk(SpotText(0x44244c)))
				{
					EquipSlot(I, CountItems(I) - 1);
					RecalcStats(I);
				}
				PortraitClose();
			}
			SaleFx();
			MoneyRoll(-TextNum);
		}
	}

	void FGame::ShopSell()
	{
		while (true)
		{
			ListCount = NumRoster;
			if (!PickMember()) return;
			const int32 I = MenuSel;
			const TArray<uint8> Items = ItemsOf(I);
			if (Items.Num() == 0)
			{
				TextArg1 = U[I].Type + 1;
				KeeperTell(SpotText(0x442464), true);
				continue;
			}
			MenuSel = ListTop = 0;
			ListCount = Items.Num();
			if (!PickPriced(Items, true)) continue;
			const int32 Slot = MenuSel;
			TextArg1 = Items[Slot] + 0xb5;
			TextNum = Data.Price(Items[Slot]) * 3 >> 2;
			const bool bYes = KeeperAsk(SpotText(0x442458));
			PortraitClose();
			if (!bYes) continue;
			SaleFx();
			MoneyRoll(TextNum);
			RemoveItem(I, Slot);
			RecalcStats(I);
		}
	}

	void FGame::ShopEquip()
	{
		ListCount = NumRoster;
		while (PickMember()) EquipMenu(MenuSel);
	}

	void FGame::ShopGive()
	{
		while (true)
		{
			KeeperTell(0x200, true);
			ListCount = NumRoster;
			if (!PickMember()) return;
			const int32 From = MenuSel;
			const TArray<uint8> Items = ItemsOf(From);
			if (Items.Num() == 0)
			{
				TextArg1 = U[From].Id + 1;
				KeeperTell(0x1ff, true);
				continue;
			}
			MenuSel = ListTop = 0;
			ListCount = Items.Num();
			if (!PickPriced(Items, true)) continue;
			const int32 Slot = MenuSel;
			KeeperTell(0x1fe, true);
			if (!PickMember()) continue;
			if (CountItems(MenuSel) == 8)
			{
				TextArg1 = U[MenuSel].Id + 1;
				KeeperTell(SpotText(0x44238d), true);
				continue;
			}
			RemoveItem(From, Slot);
			AddItem(MenuSel, Items[Slot]);
			RecalcStats(From);
		}
	}

	// ------------------------------------------------------------------ church
	void FGame::Church()
	{
		RoomOpen(0xe, 0x249, true);
		int32 Sel = 0;
		while (RoomMenu(Sel))
		{
			if (Sel == 0) ViewMembers();
			else if (Sel == 1) ShopGive();
			else if (Sel == 2) ChurchRevive();
			else ChurchPromote();
			KeeperSay(0x24a);
		}
	}

	void FGame::ChurchRevive()
	{
		auto Cost = [&](const FUnit& W) { return W.Level * Data.Exe.S16(0x442397 + W.Class * 2); };
		while (true)
		{
			TArray<uint8> Dead;
			for (int32 I = 0; I < NumRoster; ++I) if (IsGone(I)) Dead.Add((uint8)I);
			if (Dead.Num() == 0) { KeeperTell(0x24c, false); return; }
			KeeperTell(0x24d, true);
			MenuSel = ListTop = 0;
			ListCount = Dead.Num();
			const bool bPicked = PickList(Dead.Num(), 1, false, [&](FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)
			{
				const FUnit& W = U[Dead[I]];
				ListFigure(L, 14, DY, W.Type);
				L.Text(UnitName(W), 40, 121 + DY, Colour, 88);
				L.Text(RaceName(W.Race), 130, 121 + DY, Colour, 43);
				L.Text(ClassName(W.Class), 175, 121 + DY, Colour, 43);
				L.Pic(0xf, 220, 125 + DY, RoomBank);
				L.Number(Cost(W), 5, 228, 125 + DY, 0x77);
			});
			if (!bPicked) return;
			FUnit& W = U[Dead[MenuSel]];
			TextArg1 = W.Id + 1;
			TextNum = Cost(W);
			const bool bYes = KeeperAsk(0x24e, false);
			if (bYes && TextNum <= Gold)
			{
				MoneyRoll(-TextNum);
				W.Flags = 0;
				W.HP = W.HPMax;
				Money();
				PortraitClose();
				Music(0x11, 1);
				SaleFx();
				Music(0xb, 1);
				continue;
			}
			if (bYes)
			{
				Write(0, 0x1f8, 12, 157);
				Face(0);
				WaitTalk(true);
			}
			PortraitClose();
		}
	}

	void FGame::ChurchPromote()
	{
		while (true)
		{
			TArray<uint8> Who, To;
			for (int32 I = 0; I < NumRoster; ++I)
			{
				const int32 Old = U[I].Type;
				if (U[I].Level < 0x14 || Old > 0x11 || Old == 7) continue;
				if (Old == 0x10) continue;                   // the original offers it, but has no battle pictures for 0x30 and breaks
				Who.Add((uint8)I);
				To.Add((uint8)(Old == 9 && FindItemSlot(I, 0x5a) != -1 ? 0x34 : Old + (FindItemSlot(I, Data.Exe.U8(0x4423d5 + Old)) != -1 ? 0x32 : 0x20)));
			}
			if (Who.Num() == 0) { KeeperTell(0x24f, false); return; }
			KeeperTell(0x250, true);
			FlushKeys();
			MenuSel = ListTop = 0;
			ListCount = Who.Num();
			const bool bPicked = PickList(Who.Num(), 1, false, [&](FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)
			{
				const FUnit& W = U[Who[I]];
				ListFigure(L, 14, DY, W.Type);
				L.Text(UnitName(W), 40, 121 + DY, Colour, 88);
				L.Text(ClassName(W.Class), 130, 121 + DY, Colour, 43);
				L.Text(SysText(0x251), 175, 121 + DY, Colour, 62);
				L.Text(ClassName(Data.Promotion(To[I])[0]), 239, 121 + DY, Colour, 55);
			});
			if (!bPicked) return;
			const int32 I = Who[MenuSel], New = To[MenuSel], Old = U[I].Type;
			TextArg1 = Old + 1;
			const bool bYes = KeeperAsk(0x252, false);
			PortraitClose();
			if (!bYes) continue;
			if (New > 0x31) RemoveItem(I, FindItemSlot(I, New == 0x34 ? 0x5a : Data.Exe.U8(0x4423d5 + Old)));
			Music(0x10, 1);
			PromotionScene(Old, New);
			Music(0xb);
			U[I].Class = Data.Promotion(New)[0];
			U[I].Type = (uint8)New;
			Promote(I);
			FlushKeys();
		}
	}

	void FGame::PromotionScene(int32 Old, int32 New)
	{
		FadeOut();
		TArray<FUiLayer> Room;
		Swap(Room, UI.Layers);
		UI.Main = EPanel::Battle;
		UI.Battle = FBattleUI();
		FBattleUI& B = UI.Battle;
		FBattleFig& F = B.Figs[0];
		B.bScene = true;
		B.NumFigs = 1;
		B.Bg = 0;
		F.Entry = Old * 3;
		WaitTick(1);
		for (int32 K = 8; K >= 0; --K)
		{
			B.Bg = (B.Bg + 1) % 3;
			F.DX = K * 10;
			Shade(K * 6 / 63.f);
			Picture();
		}
		auto Run = [&](int32 Entry, int32 Ticks)
		{
			FAnimInfo An;
			AnimInfo(Entry, An);
			F.Entry = Entry;
			F.Frame = 0;
			for (int32 K = 1, Shown = 0; K <= Ticks; ++K)
			{
				if (K > 1 && ++Shown == An.Dur[F.Frame]) { Shown = 0; F.Frame = (F.Frame + 1) % An.Count; }
				B.Bg = K % 3;
				WaitTick(1);
			}
		};
		Run(Old * 3, 16);
		for (int32 K = 0; K < 20; ++K) { Shade(-K * 3 / 63.f); Delay(10); }
		Shade(0.f);
		Run(New * 3, 24);
		FadeOut();
		Swap(Room, UI.Layers);
		UI.Main = EPanel::None;
		FadeIn();
	}

	void FGame::Promote(int32 I)
	{
		FUnit& W = U[I];
		const uint8* G = Data.Growth(W.Type);
		FlushKeys();
		PortraitOpen(W.Type);
		TextArg1 = W.Class + 0x96;
		PortraitText(0x253, 0);
		Face(0);
		FlushKeys();
		int32 Line = GrowthRoll(&W.APBase, G, 0x1ea, 1);
		Line = GrowthRoll(&W.DPBase, G + 2, 0x1eb, Line);
		Line = GrowthRoll(&W.DXBase, G + 4, 0x1ec, Line);
		Line = GrowthRoll(reinterpret_cast<int16*>(&W.HPMax), G + 6, 0x1ed, Line);
		Line = GrowthRoll(reinterpret_cast<int16*>(&W.MPMax), G + 8, 0x1ee, Line);
		if (const int32 More = Data.Promotion(W.Type)[1])
		{
			TextNum = More;
			PortraitText(0x254, Line);
			WaitTalk(false);
			W.MV = (uint8)(W.MV + More);
		}
		RecalcStats(I);
		PortraitClose();
		W.Level = 1;
		W.Exp = 0;
		W.HP = W.HPMax;
		W.MP = W.MPMax;
		FlushKeys();
	}

	// ------------------------------------------------------------------ who comes along
	bool FGame::RequireUnit(int32 Limit, int32 Id)
	{
		for (int32 I = 0; I < Limit; ++I) if (U[I + 1].Id == Id) return true;
		PortraitOpen(0x4b);
		TextArg1 = Id + 1;
		PortraitText(0x291, 0);
		Face(0);
		WaitTalk(false);
		PortraitClose();
		return false;
	}

	void FGame::MoveRosterUnitFirst(int32 Id)
	{
		int32 From = 0;
		for (int32 I = 1; I < NumRoster; ++I) if (RosterUnits[I].Id == Id) From = I;
		if (From <= 1) return;
		const FUnit Pick = RosterUnits[From];
		for (int32 I = From; I > 1; --I) RosterUnits[I] = RosterUnits[I - 1];
		RosterUnits[1] = Pick;
	}

	bool FGame::RosterSelect()
	{
		const int32 Limit = Stage > 0x1a ? 0x13 : 0xf, N = NumRoster - 1;
		if (N > Limit)                                       // everybody comes along otherwise; the original would wait for more than there are
		{
			const TArray<FUnit> All(RosterUnits + 1, N);
			TArray<bool> Pick;
			Pick.Init(false, N);
			int32 Sel = 0, Count = 0, Done = 0;
			const int32 First = UI.Layers.Num();
			auto Draw = [&]()
			{
				UI.Layers.SetNum(First);
				FUiLayer& Left = Layer();
				Left.Pic(0x89, 5, 7);
				Heading(Left, EStr::RosterMax, 48, 11, 76, 0x49);
				Heading(Left, EStr::RosterLeft, 48, 49, 76, 0x49);
				Left.Number(Limit, 2, 61, 35, 0x1f);
				Left.Number(Limit - Count, 2, 61, 73, 0x2a);
				IdleStep();
				StatusValues(U[Sel + 1]);
				FUiLayer& L = Layer();
				L.Pic(0x15, 5, 94);
				L.Pic(0, 23 + Sel % 10 * 28, 104 + Sel / 10 * 30, 1);
				for (int32 K = 0; K < N; ++K)
					L.Add(FUiItem::Unit, 23 + K % 10 * 28, 100 + K / 10 * 30 + (Pick[K] ? 3 : 0), All[K].Type).bGrey = !Pick[K];
			};
			Draw();
			StatusSlide(true, true);
			FlushKeys();
			while (Done == 0)
			{
				uint8 K = WaitKey(EWait::Roster, Draw);
				if (K == SC_Esc) Done = -1;
				else if (K == SC_Enter || K == SC_Space)
				{
					Sfx(0, 7, true);
					Pick[Sel] = !Pick[Sel];
					Count += Pick[Sel] ? 1 : -1;
					K = SC_Right;
					if (Count == Limit)
					{
						Done = 1;
						int32 W = 1;
						for (int32 I = 0; I < 2 * N; ++I) if (Pick[I % N] == (I < N)) RosterUnits[W++] = All[I % N];
					}
				}
				if (K == SC_Left) { Sfx(0, 0); Sel = (Sel + N - 1) % N; }
				else if (K == SC_Right) { Sfx(0, 0); Sel = (Sel + 1) % N; }
				else if (K == SC_Up && Sel > 9) { Sfx(0, 0); Sel -= 10; }
				else if (K == SC_Down && Sel < N - 10) { Sfx(0, 0); Sel += 10; }
				Draw();
			}
			StatusSlide(false, true);
			UI.Layers.SetNum(First);
			Touch();
			if (Done != 1) return false;
		}
		bool bOk = true;
		if (Stage == 0x10 && RosterHas(0x12)) bOk = RequireUnit(Limit, 0x12);
		else if (Stage == 0x11 || Stage == 0x13 || Stage > 0x19) bOk = RequireUnit(Limit, 9);
		else if (Stage == 0x12) bOk = RequireUnit(Limit, 0x10);
		else if (Stage == 0x14) bOk = RequireUnit(Limit, 0x15);
		else if (Stage == 0x15 || Stage == 0x16) bOk = RequireUnit(Limit, 0x18);
		else if (Stage == 0x19) bOk = RequireUnit(Limit, 9) && RequireUnit(Limit, 0x1d);
		if (!bOk) return false;
		if (Stage == 0x11 || Stage == 0x13 || Stage > 0x19) MoveRosterUnitFirst(9);
		else if (Stage == 0x14) MoveRosterUnitFirst(0x15);
		else if (Stage == 0x15 || Stage == 0x16) MoveRosterUnitFirst(0x18);
		else if (Stage == 0x19) { MoveRosterUnitFirst(9); MoveRosterUnitFirst(0x1d); }
		return Ask(0x292);
	}
}
