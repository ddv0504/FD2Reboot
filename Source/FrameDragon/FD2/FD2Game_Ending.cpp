// Game over, the monk's light in chapter 21 and the ending with its credits: pictures over a black screen, step by step as the original shows them.
#include "FD2Game.h"

namespace FD2
{
	void FGame::GameOver()
	{
		Music(-1, 1);
		WaitTick(1);
		FadeOut();
		UI.Layers.Reset();
		UI.Main = EPanel::Black;
		Layer().Add(FUiItem::Frame, 0, 0, 0x4f, 0);
		FadeIn();
		WaitTick(9);
		UI.Layers[0].Add(FUiItem::Frame, 0, 0, 0x4f, 1);
		Touch();
		WaitTick(0x24);
		UI.Layers.Reset();
		UI.Main = EPanel::None;
	}

	void FGame::MonkLight()
	{
		ScrollTo(0xe, 8);
		int32 K = 1;
		auto Play = [&](int32 End, bool bWater)
		{
			FUiLayer& L = Layer();   // over the frame of the map window too
			L.bOnMap = true;
			for (int32 I = 0; I < 2; ++I) L.Add(FUiItem::Frame, -4 - 24 * CurSX, -4 - 24 * CurSY, 0x22);
			for (; K < End; ++K)
			{
				L.Items[1].B = K;
				Touch();
				if (bWater) WaterStep();
				WaitTick(3);
				FlushKeys();
			}
			UI.Layers.Pop();
		};
		Play(0x45, true);
		PlayAfm(0, 0xf, 0, false);
		Light(63);
		Delay(100);
		Light(0);
		Delay(500);
		UI.Cinema = FCinemaUI();
		UI.Main = EPanel::None;
		Play(0x65, false);
		Redraw(0);
	}

	void FGame::Page(FUiLayer& L, int32 Index, int32 X, int32 Y, int32 RowH)
	{
		TArray<FString> Rows;
		Data.PlainString(TextBank, Index).ParseIntoArray(Rows, TEXT("\n"), false);
		for (int32 K = 0; K < Rows.Num(); ++K) L.Text(Rows[K], X, Y + K * RowH);
	}

	void FGame::Ending()
	{
		bSkipTalk = false;
		const bool bAlone = Stage == 0x1a;       // the first of the two endings
		// pictures of FDOTHER[0x36] over its sky, moved to the right
		auto Show = [&](std::initializer_list<FIntPoint> Over)
		{
			UI.Layers.Reset();
			FUiLayer& L = Layer();
			L.Add(FUiItem::Frame, 0, 0, 0x36, 0);
			for (const FIntPoint& F : Over) L.Add(FUiItem::Frame, F.Y, 0, 0x36, F.X);
			Touch();
		};
		auto Talk = [&](int32 Type, int32 Text)
		{
			FlushKeys();
			PortraitOpen(Type);
			FlushKeys();
			UI.bSkipHint = bMaySkip;             // remake: Esc leads to the credits
			UI.Layers.Last().Clip.Min.X = 88;    // the face covers the edge of the first letters
			Write(TextBank, Text, 84, 119);
			Face(0);
			WaitTalk(false);
			PortraitClose();
			UI.bSkipHint = false;
			FlushKeys();
		};
		FadeOut();
		UI.Main = EPanel::Black;
		Show({});
		FadeIn();
		Delay(1000);
		UI.Layers.Reset();
		PlayAfm(2, 100, 0, false);
		UI.Cinema = FCinemaUI();
		UI.Main = EPanel::Black;
		Show({ { 9, 0 } });
		DimTo(0x3f, 4);
		Delay(2000);
		if (bAlone) Talk(4, 0x11);
		else
		{
			Talk(0x25, 2);
			Talk(0x15, 3);
			Talk(0x1a, 4);
			Talk(0x69, 5);
			Talk(0x20, 6);
		}
		Delay(500);
		for (int32 K = 0; K < 3; ++K) { DimTo(0x3f, 4); Delay(200); }
		for (int32 K = 0xc; K < 0x6d; ++K) { Show({ { K, 0 } }); Delay(20); }
		Show({});
		if (bAlone)
		{
			Talk(0x15, 0x12);
			Talk(0x18, 0x13);
			Talk(0x1a, 0x14);
		}
		else Talk(0x2d, 7);
		Delay(2000);
		// both come together
		for (int32 K = 0, Right = 130; K < 40; ++K)
		{
			Delay(20);
			Show({ { K % 4 + 1, Right }, { K % 4 + 5, K * 2 - 80 } });
			Right -= K < 0x19 ? 4 : 2;
		}
		Show({ { 1, 0 }, { 5, 0 } });
		if (bAlone)
		{
			Talk(0x20, 0x15);
			Talk(0x24, 0x16);
			Talk(0x20, 0x17);
		}
		else
		{
			Talk(0x20, 8);
			Talk(0x24, 9);
		}
		for (int32 K = 0; K < 200; ++K)
		{
			Delay(20);
			Show({ { K % 4 + 1, 0 }, { K % 4 + 5, 0 } });
			Darken(FMath::Max(0, K - 0x87));
		}
		UI.Layers.Reset();
		bSkipTalk = false;
		EndingCredits();
		EndingStaff();
	}

	void FGame::EndingCredits()
	{
		InitStage(0x1e);
		const bool bLaidOut = Data.Language() <= ELang::ZhHans;
		Page(Layer(), 0x2c, 48, 240, 25);
		if (!bLaidOut)
		{
			for (FUiItem& I : UI.Layers[0].Items)
			{
				I.S.TrimStartAndEndInline();
				I.X = 160 - Data.TextWidth(I.S) / 2;
			}
		}
		for (int32 Row = 0, Dark = 0x28; Row < 500; ++Row)
		{
			UI.Layers[0].Y = -Row;
			Darken(Dark);
			if (Row < 200 && Dark && Row % 5 == 0) --Dark;
			if (Row > 300 && Row % 5 == 0) ++Dark;
			WaitTick(1);
		}

		UI.Layers.Reset();
		Layer().Pic(-1, 0, 0, 0x38);
		Music(4);
		int32 Blink = 0;
		for (int32 N = NumRoster - 1; N >= 0; --N)
		{
			const FUnit& W = U[N < 2 ? 1 - N : N];
			FAnimInfo Idle, Attack;
			AnimInfo(W.Type * 3, Idle);
			AnimInfo(W.Type * 3 + 1, Attack);
			UI.Layers.SetNum(1);
			FUiLayer& L = Layer();
			L.Add(FUiItem::Battler, 0, 0, W.Type * 3);
			for (int32 K = 8; K >= 0; --K)
			{
				L.X = K * 10;
				Darken(K * 6);
				Picture();
			}
			int32 Frame = 0, Shown = 0;
			auto Breathe = [&](FUiItem& I)
			{
				I.B = Frame;
				if (++Shown >= (Idle.Dur.IsValidIndex(Frame) ? Idle.Dur[Frame] : 1))
				{
					Shown = 0;
					Frame = Idle.Count ? (Frame + 1) % Idle.Count : 0;
				}
				Touch();
				WaitTick(1);
			};
			for (int32 K = 0; K < 20; ++K) Breathe(L.Items[0]);
			for (int32 K = 0; K < Attack.Start; ++K)
			{
				L.Items[0].A = W.Type * 3 + 1;
				L.Items[0].B = K;
				Touch();
				WaitTick(Attack.Dur[K]);
			}
			auto Fill = [&](int32 Story)
			{
				L.Items.Reset();
				L.Face(W.Type, 8, 10, false);
				L.Add(FUiItem::Battler, 0, 0, W.Type * 3);
				Page(L, 10, 105, 18, 0);
				L.Text(UnitName(W), 155, 18);
				Page(L, 11, 105, 38, 0);
				L.Text(ClassName(W.Class), 155, 38);
				if (bLaidOut) { Page(L, Story, 8, 100, 20); return; }
				// a translation needs more room: smaller letters, and rows as close as it takes
				const TArray<FString> Rows = Wrap(Data.PlainString(TextBank, Story), 304 * 6 / 5, 6);
				for (int32 K = 0; K < Rows.Num(); ++K) L.Text(Rows[K], 8, 100 + K * FMath::Min(20, 96 / Rows.Num())).Size = 5;
			};
			UI.Layers[0].Items.SetNum(1);
			UI.Layers[0].Box(5, 7, 5, 5);
			Fill(W.Id + 0xc);
			for (int32 K = 0; K < (N ? 0xdc : 0x1b8); ++K)
			{
				if (K == 0xdc) Fill(0x2d);
				Blink = Blink ? Blink - 1 : (Rand() & 0x1f) + 0x28;
				L.Items[0].B = Blink < 2 ? 3 : 0;
				Breathe(L.Items[1]);
				if (KeyHit())
				{
					N = FMath::Min(N, 1);        // the last one comes next
					FlushKeys();
				}
			}
			FadeOut();
			UI.Layers[0].Items.SetNum(1);
		}
		UI.Layers.Reset();
	}

	void FGame::EndingStaff()
	{
		Music(-1, 1);
		WaitTick(0x32);
		Layer().Pic(-1, 0, 0, 0x3c);
		FadeIn();
		Music(0x12);
		WaitTick(0x50);
		FadeOut();
		UI.Layers.Reset();
		for (int32 K = 0; K < 20; ++K)
		{
			const int32 Bg = Data.Exe.U8(0x442711 + K);
			for (int32 I = 0; I < 2; ++I)
			{
				U[I].Type = Data.Exe.U8(0x4426e9 + I * 20 + K);
				U[I].Side = U[I].Type < 0x4c ? Side_Player : Side_Enemy;
				U[I].HP = 1;
			}
			const int32 A = U[0].Type, D = U[1].Type;
			DuelBg = Bg;
			SceneOpen(0, 1, Bg);
			SceneIntro(0, A * 3, D * 3, false, A == 0x1a || A == 0x36 || D == 0x37 ? 3 : Bg);
			AnimatedStrikes(0, 1);
			DuelBg = 1;
			AnimatedStrikes(1, 0);
			DuelBg = 0;
			FBattleUI& B = UI.Battle;
			B.Pal = 0x39;
			Touch();
			WaitTick(0x14);
			B.Fx[0] = FBattleFx();
			B.Fx[0].Entry = 0x3a;
			B.Fx[0].Frame = K;
			B.NumFx = 1;
			Touch();
			WaitTick(0x4e);
			FadeOut();
			B = FBattleUI();
			UI.Main = EPanel::Black;
		}
		WaitTick(0x32);
		Layer().Pic(-1, 0, 0, 0x3b);
		FadeIn();
		// remake: a key leads back to the title, the original stays here for good
		FlushKeys();
		WaitKey(EWait::Talk, []() {});
		FadeOut();
		UI.Layers.Reset();
		UI.Main = EPanel::None;
	}
}
