// Boxes, menus, lists and texts over the map, step by step as the original draws them (FD2Ui.h).
#include "FD2Game.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FD2
{
	static constexpr int32 LineH = 19;                       // of a text
	static const FIntRect MapWindow(4, 4, 316, 196);

	// ------------------------------------------------------------------ pictures and keys
	FUiLayer& FGame::Layer(bool bMap)
	{
		FUiLayer& L = UI.Layers.AddDefaulted_GetRef();
		if (bMap) L.Clip = MapWindow;
		return L;
	}

	void FGame::Picture()
	{
		Touch();
		WaitSkippable(DrawTime);
	}

	void FGame::MapFrame(bool bCursor, bool bPanel)
	{
		AnimCounters();
		UI.Cursor = bCursor ? CursorMode : 0;
		UI.Panel.Items.Reset();
		if (bPanel && TerrainPanel && PanelEnabled) GroundPanel();
		Touch();
	}

	void FGame::GroundPanel()
	{
		FUiLayer& P = UI.Panel;
		P.Clip = MapWindow;
		if (CurSY > 5 && CurSX < 3) PanelX = 0xf2;           // out of the way of the cursor
		else if (CurSY > 5 && CurSX > 9) PanelX = 1;
		const int32 X = PanelX + 4;
		P.Pic(0x82, X, 161);
		P.Add(FUiItem::Ground, X + 6, 166, CurX, CurY);
		const int32 T = CellInfo(CurX, CurY).Terrain * 4;
		auto Percent = [&](int32 V, int32 Y)
		{
			P.Pic(V < 0 ? 0x84 : 0x83, X + 43, Y);
			P.Number(FMath::Abs(V), 2, X + 51, Y, 0x1f);
		};
		Percent(Data.Exe.S32(0x441a12 + T), 169);
		Percent(Data.Exe.S32(0x441a2a + T), 180);
		const int32 I = UnitAtCursor();
		if (I == -1 || U[I].Type == 0x79 || (U[I].Race == 10 && U[I].Side == Side_Ally)) return;
		P.Add(FUiItem::Unit, X + 6, 166, U[I].Figure());
		P.NumberOf(U[I].HP, U[I].HPMax, 3, X + 9, 182);
	}

	uint8 FGame::WaitKey(EWait For, TFunctionRef<void()> Step)
	{
		UI.Waiting = For;
		Host.SetAwaitingInput(true);
		while (!Host.KeyHit())
		{
			FString Dbg;
			if (Host.PollDebug(Dbg)) { Host.SetAwaitingInput(false); RunDebug(Dbg); UI.Waiting = For; Host.SetAwaitingInput(true); }
			if (For < EWait::Minimap) WaterStep();
			Step();
			Touch();
			Host.Wait(TickTime);
			++Clock;
		}
		Host.SetAwaitingInput(false);
		uint8 Scan = (uint8)(Host.ReadKey() >> 8);
		UI.Waiting = EWait::None;
		if (Scan == SC_KpEnter || Scan == SC_Ins) Scan = SC_Enter;
		if (Scan == SC_Del) Scan = SC_Esc;
		return Scan;
	}

	void FGame::Face(int32 Picture)
	{
		if (!UI.Layers.IsValidIndex(FaceLayer)) return;
		FUiLayer& L = UI.Layers[FaceLayer];
		if (FaceLayer == RoomLayer)
		{
			// who keeps the room: over its picture and over what SaleFx has put there
			static const FIntPoint At[5] = { { 123, 13 }, { 107, 5 }, { 99, 12 }, { 118, 4 }, { 124, 11 } };
			L.Items.SetNum(1);
			L.Face(Keeper, At[Keeper - 0x80].X, At[Keeper - 0x80].Y, false);
		}
		L.Items.Last().B = Picture;
	}

	uint8 FGame::WaitTalk(bool bArrow)
	{
		int32 Since = Tick(), Blink = Rand() % 0x1e + 2, Count = 0;
		bool bShut = false;
		if (bArrow) UI.Layers.Last().Pic(0x12, (TextTop > 100 ? 95 : 15) + (Map.Num() ? 96 : 48), TextTop + 62);
		if (!bSkipTalk) FlushKeys();                         // remake: a key pressed while the text was typed has already shown the rest of it
		const uint8 Key = bSkipTalk ? (uint8)SC_Enter : WaitKey(EWait::Talk, [&]()
		{
			if (Tick() - Since < 2) return;
			Since = Tick();
			if (bArrow && ++Count == 3)
			{
				Count = 0;
				UI.Layers.Last().Items.Last().B ^= 1;
			}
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
		if (bArrow) UI.Layers.Last().Items.Pop();
		if (Key == SC_Esc && UI.bSkipHint) bSkipTalk = true;
		return Key;
	}

	void FGame::Letter()
	{
		if (++MouthCount == 2)
		{
			MouthCount = 0;
			MouthStep = (MouthStep + 1) % 4;
			Face(MouthStep == 3 ? 1 : MouthStep);
		}
		Sfx(0, 2);
		WaitTick(1);
	}

	void FGame::ScrollText()
	{
		FUiLayer& L = UI.Layers.Last();
		for (int32 K = 0; K < 6; ++K)
		{
			for (FUiItem& I : L.Items) I.Y -= K < 5 ? 3 : 4;
			Picture();
		}
		L.Items.RemoveAll([&](const FUiItem& I) { return I.Y + 16 < L.Clip.Min.Y; });
		TextY -= LineH;
	}

	void FGame::NewLine()
	{
		if (TextY + LineH > TextTop + 60) ScrollText();
		TextY += LineH;
		UI.Layers.Last().Text(FString(), TextX, TextY).B = 0x4a;
	}

	// A translation is broken into lines here, between words where it has any; further lines are set in like those of the original.
	static void WrapLine(const FData& Data, const FString& S, int32 Width, TArray<FString>& Out)
	{
		const bool bSetIn = S.StartsWith(TEXT("『")) || S.StartsWith(TEXT("　"));
		FString Line;
		for (const TCHAR C : S)
		{
			if (Data.TextWidth(Line) + Data.TextWidth(FString::Chr(C)) > Width)
			{
				int32 Space = INDEX_NONE;
				if (C != TEXT(' ')) Line.FindLastChar(TEXT(' '), Space);
				const FString Rest = Space > 0 ? Line.Mid(Space + 1) : FString();
				Out.Add(Space > 0 ? Line.Left(Space) : Line);
				Line = (bSetIn ? TEXT("　") : TEXT("")) + Rest;
				if (C == TEXT(' ')) continue;
			}
			Line.AppendChar(C);
		}
		Out.Add(Line);
	}

	TArray<FString> FGame::Wrap(FString S, int32 Width, int32 MaxRows) const
	{
		while (S.RemoveFromEnd(TEXT("\n"))) {}
		TArray<FString> Given, Rows;
		S.ParseIntoArray(Given, TEXT("\n"), false);
		for (const FString& G : Given) WrapLine(Data, G, Width, Rows);
		if (Rows.Num() > FMath::Min(MaxRows, Given.Num()))
		{
			// the line breaks of the translation do not fit the box: it runs on without them, in rows as narrow as it takes to leave no word alone in the last one
			for (int32 K = 1; K < Given.Num(); ++K) Given[K] = Given[K].TrimStart();
			const FString All = FString::Join(Given, TEXT(" "));
			Rows.Reset();
			WrapLine(Data, All, Width, Rows);
			for (int32 W = Width - 8; Rows.Num() > 1 && Data.TextWidth(Rows.Last()) < 64; W -= 8)
			{
				TArray<FString> Same;
				WrapLine(Data, All, W, Same);
				if (Same.Num() != Rows.Num()) break;
				Rows = MoveTemp(Same);
			}
		}
		return Rows;
	}

	void FGame::Type(const FTextChunk& Ch)
	{
		// One letter and its sound per tick. A translation takes as long as the letters of the original; a key shows the rest at once.
		int32 N = Ch.Letters;
		if (Ch.Text.Contains(TEXT("{A1}"))) N += Data.Letters(0, TextArg1);
		if (Ch.Text.Contains(TEXT("{A2}"))) N += Data.Letters(0, TextArg2);
		if (Ch.Text.Contains(TEXT("{N}"))) N += FString::FromInt(TextNum).Len();
		FString S = ResolveTokens(Ch.Text);
		TArray<FString> Rows;
		const bool bLaidOut = Data.Language() == ELang::ZhHant || Data.Language() == ELang::ZhHans;
		if (bLaidOut) S.ParseIntoArray(Rows, TEXT("\n"), false);
		else Rows = Wrap(S, TextX < 60 && TextTop > 100 ? 288 : 208, 4);
		int32 Len = 0, Done = 0, Ticks = 0;
		for (const FString& R : Rows) Len += R.Len();
		bool bFast = bSkipTalk;
		for (int32 R = 0; R < Rows.Num(); ++R)
		{
			if (R > 0)
			{
				NewLine();
				if (!bLaidOut && Unread == 3 && Rows.Num() - R > 1)
				{
					Face(0);
					WaitTalk(true);
					Unread = 0;
					bFast = bSkipTalk;
				}
				++Unread;
			}
			for (const TCHAR C : Rows[R])
			{
				UI.Layers.Last().Items.Last().S.AppendChar(C);
				++Done;
				for (; !bFast && Ticks < (int64)Done * N / Len; ++Ticks)
				{
					if (KeyHit())
					{
						const uint8 Scan = (uint8)(Host.ReadKey() >> 8);
						bSkipTalk = UI.bSkipHint && (Scan == SC_Esc || Scan == SC_Del);
						bFast = true;
						break;
					}
					Letter();
				}
			}
		}
		Touch();
	}

	void FGame::Write(int32 Bank, int32 Index, int32 X, int32 Y)
	{
		TArray<FTextChunk> Chunks;
		Data.GetChunks(Bank, Index, Chunks);
		if (Data.Language() > ELang::ZhHans) for (int32 K = Chunks.Num() - 2; K >= 0; --K)
		{
			// a page of the original may end within a sentence of the translation: that runs on, and Type turns the pages
			const FString Page = Chunks[K].Text.TrimEnd();
			if (Chunks[K].End != TC_Page || Page.IsEmpty() || FString(TEXT(".!?』…~」)")).Contains(Page.Right(1))) continue;
			Chunks[K + 1].Text = Page + TEXT("\n") + Chunks[K + 1].Text;
			Chunks[K + 1].Letters += Chunks[K].Letters;
			Chunks.RemoveAt(K);
		}
		if (X)
		{
			// in the box that is open; what a translation has written there may be longer than the original's: on the first free row then
			TextX = X;
			const TArray<FUiItem>& Rows = UI.Layers.Last().Items;
			const int32 Free = TextY + (Rows.Num() && Rows.Last().S.IsEmpty() ? 0 : LineH);
			TextY = Y > TextTop + 8 && Data.Language() > ELang::ZhHans ? FMath::Max(Y, Free) : Y;
			while (TextY > TextTop + 60) ScrollText();
			UI.Layers.Last().Text(FString(), X, TextY).B = 0x4a;
			Unread = 1;
		}
		bool bBox = false, bFar = false;                     // a box for every speaker, which flies in from where he stands
		for (const FTextChunk& Ch : Chunks)
		{
			if (!Ch.Text.IsEmpty()) Type(Ch);
			if (Ch.End == TC_Page)
			{
				NewLine();
				Face(0);
				WaitTalk(true);
				Unread = 1;
				continue;
			}
			if (bBox)
			{
				Face(0);
				WaitTalk(false);
				TalkClose(bFar);
			}
			if (Ch.End == TC_End) break;
			int32 Portrait = 0, Box = 0, Focus = -1;
			FString Speaker;
			SpeakerFor(Ch.End, Ch.Arg, Portrait, Box, Speaker, Focus);
			bFar = Focus >= 0 && U == BattleUnits && Focus < NU;
			TalkOpen(Portrait, Box, bFar ? Focus : -1);
			bBox = true;
		}
	}

	// ------------------------------------------------------------------ talk boxes
	void FGame::TalkOpen(int32 Portrait, int32 Box, int32 Speaker)
	{
		const int32 T = Box ? 0x70 : 2;
		BoxLayer = UI.Layers.Num();
		FaceLayer = -1;
		UI.bSkipHint = bMaySkip;
		if (Speaker >= 0)
		{
			CursorMode = 0;
			CursorTo(U[Speaker].X, U[Speaker].Y);
			CursorMode = 1;
			if (const int32 N = CurSX + CurSY)
			{
				FUiLayer& L = Layer();
				L.Pic(0, 0, 0);
				L.X = 5;
				L.Y = T;
				L.Steps = N;
				for (int32 I = 0; I <= N; ++I) { L.Step = I; Delay(10); }
				UI.Layers.Pop();
			}
		}
		FUiLayer& L = Layer();
		for (int32 K = 1; K < 5; ++K)
		{
			L.Items.Reset();
			L.Box(5, T, K * 4, K + 1);
			Delay(10);
		}
		L.Items.Reset();
		L.Box(5, T, 0x13, 5);
		if (!bSkipTalk) FlushKeys();
		if (Box) L.Face(Portrait, 8, 115, true);
		else L.Face(Portrait, 232, 5, false);
		FaceLayer = BoxLayer;
		TextX = Box ? 95 : 15;
		TextY = TextTop = T + 7;
		Unread = 1;
		FUiLayer& Text = Layer();
		Text.Clip.Min.Y = TextTop;
		Text.Text(FString(), TextX, TextY).B = 0x4a;
		Touch();
	}

	void FGame::TalkClose(bool bFar)
	{
		const int32 T = TextTop - 7;
		UI.Layers.SetNum(BoxLayer);
		UI.bSkipHint = false;
		FaceLayer = -1;
		FUiLayer& L = Layer();
		for (int32 K = 4; K > 0; --K)
		{
			L.Items.Reset();
			L.Box(5, T, K * 4, K + 1);
			Delay(10);
		}
		const int32 N = CurSX + CurSY;
		if (bFar && N)
		{
			L.Items.Reset();
			L.Pic(0, 0, 0);
			L.X = 5;
			L.Y = T;
			L.Steps = -N;
			for (int32 I = 0; I <= N; ++I) { L.Step = I; Delay(10); }
		}
		UI.Layers.SetNum(BoxLayer);
		Touch();
	}

	void FGame::Say(int32 Index)
	{
		// -FD2LogCast: list who is on the map and who speaks, for each dialogue (art roster per chapter)
		static const bool bLogCast = FParse::Param(FCommandLine::Get(), TEXT("FD2LogCast"));
		if (bLogCast)
		{
			for (int32 I = 0; U && I < NU; ++I)
				UE_LOG(LogTemp, Display, TEXT("FD2Cast stage %d bank %d text %d unit %d type %d side %d flags %d hp %d at %d,%d %s"), Stage, TextBank,
					Index, I, U[I].Type, U[I].Side, U[I].Flags, U[I].HPMax, U[I].X, U[I].Y, *UnitName(U[I]));
			TArray<FTextChunk> Chunks;
			Data.GetChunks(TextBank, Index, Chunks);
			for (const FTextChunk& Ch : Chunks)
			{
				if (Ch.End == TC_End || Ch.End == TC_Page) continue;
				int32 Pt = -1, Bx = 0, Fc = -1;
				FString Sp;
				SpeakerFor(Ch.End, Ch.Arg, Pt, Bx, Sp, Fc);
				UE_LOG(LogTemp, Display, TEXT("FD2Cast stage %d bank %d text %d portrait %d %s"), Stage, TextBank, Index, Pt, *Sp);
			}
		}
		Write(TextBank, Index);
	}

	// ------------------------------------------------------------------ messages
	void FGame::BoxIn()
	{
		Kept = TArray<FUiLayer>(&UI.Layers[BoxLayer], UI.Layers.Num() - BoxLayer);
		if (RoomLayer >= 0) KeptRoom = UI.Layers[RoomLayer].Items;
		for (int32 K = 5; K >= 0; --K)
		{
			for (int32 I = BoxLayer; I < UI.Layers.Num(); ++I) UI.Layers[I].Y = 13 * K;
			Picture();
		}
	}

	void FGame::PortraitOpen(int32 Type)
	{
		BoxLayer = UI.Layers.Num();
		FUiLayer& L = Layer();
		L.Box(5, 0x70, 0x13, 5);
		const bool bKeeper = Type >= 0x80 && Type <= 0x84;   // the faces of these are in the room
		if (!bKeeper) L.Face(Type, 8, 115, true);
		FaceLayer = bKeeper ? RoomLayer : BoxLayer;
		BoxIn();
		TextTop = 119;
		TextY = 0;
		Layer().Clip.Min.Y = TextTop;
	}

	void FGame::PortraitText(int32 Index, int32 Line)
	{
		if (Index < 0x1e8) Write(0, Index, 99, 127 + LineH * Line);
		else Write(0, Index, 95, 119 + LineH * Line);
	}

	void FGame::PortraitClose()
	{
		UI.Layers.SetNum(BoxLayer);
		UI.Layers.Append(Kept);
		if (RoomLayer >= 0) UI.Layers[RoomLayer].Items = KeptRoom;
		FaceLayer = RoomLayer;
		for (int32 K = 1; K < 6; ++K)
		{
			for (int32 I = BoxLayer; I < UI.Layers.Num(); ++I) UI.Layers[I].Y = 13 * K;
			Picture();
		}
		UI.Layers.SetNum(BoxLayer);
		if (U == BattleUnits && UI.Main == EPanel::None) Redraw();
		else Touch();
	}

	int32 FGame::YesNo()
	{
		MenuSel = 0;
		int32 Blink = Rand() % 0x1e + 2, Result_ = 0;
		bool bShut = false;
		if (U == BattleUnits) MapFrame(false, false);
		const int32 Icons = UI.Layers.Num();
		FUiLayer& L = Layer(true);
		for (int32 K = 0; K < 2; ++K) L.Icon((0x10 + K) * 3, 248, 168);
		for (int32 K = 1; K < 5; ++K)
		{
			L.Items[0].X = 248 - 4 * K;
			L.Items[1].X = 248 + 4 * K;
			Picture();
		}
		while (Result_ == 0)
		{
			const uint8 K = WaitKey(EWait::YesNo, [&]()
			{
				if (Tick() - MenuTick < 2) return;
				MenuTick = Tick();
				MenuPhase = (MenuPhase + 1) % 4;
				if (U == BattleUnits) MapFrame(false, false);
				if (bShut)
				{
					Face(0);
					Blink = Rand() % 0x1e + 10;
					bShut = false;
				}
				else if (Blink-- == 0)
				{
					Face(3);
					bShut = true;
				}
				for (int32 S = 0; S < 2; ++S) UI.Layers[Icons].Items[S].B = (0x10 + S) * 3 + (S == MenuSel ? MenuPhase / 2 : 0);
			});
			if (K == SC_Enter || K == SC_Space) Result_ = 1;
			else if (K == SC_Esc) Result_ = -1;
			else if (K == SC_Left) MenuSel = 0;
			else if (K == SC_Right) MenuSel = 1;
		}
		MenuPhase = 0;
		Kept = TArray<FUiLayer>(&UI.Layers[BoxLayer], Icons - BoxLayer);
		return Result_;
	}

	void FGame::YesNoClose()
	{
		if (U == BattleUnits) MapFrame(false, false);
		FUiLayer& L = UI.Layers.Last();
		for (int32 K = 3; K >= 0; --K)
		{
			for (int32 S = 0; S < 2; ++S) L.Items[S].B = (0x10 + S) * 3;
			L.Items[0].X = 248 - 4 * K;
			L.Items[1].X = 248 + 4 * K;
			Picture();
		}
		UI.Layers.Pop();
		Touch();
	}

	// ------------------------------------------------------------------ cross menu
	int32 FGame::CrossMenu(const int32* Labels, int32* Disabled, const int32* AtOpening, bool bKeepSel)
	{
		static const FIntPoint Way[4] = { { 0, -5 }, { -6, 0 }, { 6, 0 }, { 0, 5 } };
		Sfx(0, 8);
		MapFrame(false, true);
		FUiLayer& L = Layer(true);
		L.bOnMap = true;
		for (int32 K = 0; K < 4; ++K) L.Icon(Labels[K] * 3 + ((AtOpening ? AtOpening : Disabled)[K] ? 2 : 0), 0, 2);
		const int32 I = UnitAtCursor();
		if (I != -1) L.Add(FUiItem::Figure, 0, 0, I);
		for (int32 S = 0; S < 4; ++S)
		{
			for (int32 K = 0; K < 4; ++K) { L.Items[K].X += Way[K].X; L.Items[K].Y += Way[K].Y; }
			Picture();
		}
		L.Items[0].Y = -20;
		L.Items[3].Y = 24;
		if (!bKeepSel) for (MenuSel = 0; MenuSel < 4 && Disabled[MenuSel]; ++MenuSel) {}
		int32 R = 0;
		while (R == 0)
		{
			const uint8 K = WaitKey(EWait::Menu, [&]()
			{
				if (Tick() - MenuTick > 3) { MenuPhase = MenuPhase ? 0 : 1; MenuTick = Tick(); }
				MapFrame(false, true);
				for (int32 S = 0; S < 4; ++S) UI.Layers.Last().Items[S].B = Labels[S] * 3 + (Disabled[S] ? 2 : 0) + (S == MenuSel ? MenuPhase : 0);
			});
			if (K == SC_Esc) R = -1;
			else if (K == SC_Space || K == SC_Enter) R = 1;
			else if (K == SC_Up && Disabled[0] == 0) MenuSel = 0;
			else if (K == SC_Down && Disabled[3] == 0) MenuSel = 3;
			else if (K == SC_Left && Disabled[1] == 0) MenuSel = 1;
			else if (K == SC_Right && Disabled[2] == 0) MenuSel = 2;
		}
		Sfx(0, 8);
		FUiLayer& C = UI.Layers.Last();
		for (int32 S = 0; S < 4; ++S)
		{
			for (int32 K = 0; K < 4; ++K)
			{
				FUiItem& Icon = C.Items[K];
				Icon.B = Labels[K] * 3 + (Disabled[K] ? 2 : 0);
				Icon.X -= Way[K].X;
				Icon.Y -= Way[K].Y;
			}
			Picture();
		}
		UI.Layers.Pop();
		FlushKeys();
		return R;
	}

	// ------------------------------------------------------------------ status page, items, spells
	void FGame::UnitPanel(FUiLayer& L, const FUnit& W, int32 X, int32 Y) const
	{
		L.Pic(0x16, X, Y);
		L.Text(UnitName(W), X + 5, Y + 4);
		L.Number(W.Level, 2, X + 132, Y + 4, 0x1f);
		L.Gauge(W.HP, W.HPMax, X + 21, Y + 22, 0x17);
		L.Gauge(W.MP, W.MPMax, X + 21, Y + 31, 0x1a);
		L.NumberOf(W.HP, W.HPMax, 3, X + 126, Y + 21);
		L.NumberOf(W.MP, W.MPMax, 3, X + 126, Y + 30);
	}

	void FGame::StatusValues(const FUnit& W)
	{
		FUiLayer& B = Layer();
		B.Pic(0x14, 92, 7);
		B.Gauge(W.HP, W.HPMax, 198, 33, 0x17);
		B.Gauge(W.MP, W.MPMax, 198, 52, 0x1a);
		B.NumberOf(W.HP, W.HPMax, 3, 267, 41);
		B.NumberOf(W.HPMax, W.HPMax, 3, 293, 41);
		B.NumberOf(W.MP, W.MPMax, 3, 267, 59);
		B.NumberOf(W.MPMax, W.MPMax, 3, 293, 59);
		auto Base = [&](int32 K) { return W.Status[K] ? 0x77 : 0x2a; };
		B.Number(W.Level, 2, 157, 33, 0x2a);
		B.Number(W.Exp, 2, 157, 44, 0x2a);
		B.Number(W.MV, 2, 157, 55, 0x2a);
		B.Number(W.AP, 3, 157, 67, Base(0));
		B.Number(W.DP, 3, 157, 79, Base(1));
		B.Number(W.DXBase, 3, 117, 55, 0x2a);
		B.Number(W.HIT, 3, 117, 67, Base(2));
		B.Number(W.EV, 3, 117, 79, Base(2));
		B.Text(UnitName(W), 99, 13, 0xcd, 108);
		B.Text(RaceName(W.Race), 211, 13, 0xcd, 38);
		B.Text(ClassName(W.Class), 251, 13, 0xcd, 60);
		B.Pic(W.Side == Side_Enemy ? 0x36 : 0x35, 101, 30);
		for (int32 K = 0; K < 3; ++K) if (W.Status[3 + K]) B.Pic(0x37 + K, 194 + 35 * K, 68);
	}

	void FGame::StatusBoxes(int32 I, bool bSpells)
	{
		FaceLayer = UI.Layers.Num();
		FUiLayer& A = Layer();
		A.Box(5, 7, 5, 5);
		A.Face(U[I].Type, 8, 10, false);
		StatusValues(U[I]);
		Layer();
		StatusList(I, bSpells, -1);
	}

	void FGame::StatusOpen(int32 I, bool bSpells)
	{
		StatusBoxes(I, bSpells);
		StatusSlide(true, !bSpells);
		FlushKeys();
	}

	void FGame::StatusList(int32 I, bool bSpells, int32 Selected)
	{
		FUiLayer& L = UI.Layers.Last();
		L.Items.Reset();
		L.Pic(0x15, 5, 94);
		if (bSpells)
		{
			uint8 Spells[40];
			const int32 N = SpellList(I, Spells);
			for (int32 K = 0; K < N; ++K)
			{
				const int32 X = 18 + K / 4 * 100, Y = 103 + K % 4 * 22;
				L.Text(SpellName(Spells[K]), X, Y, K == Selected ? 0xc9 : 0xcd, 50);
				L.Pic(0x5c, X + 50, Y + 5);
				L.Number(Data.Spell(Spells[K])[5], 2, X + 73, Y + 5, 0x2a);
			}
			return;
		}
		for (int32 S = 0, K = 0; S < 8; ++S)
		{
			if (U[I].Slot[S].Flag & Slot_Empty) continue;
			const int32 X = 42 + K / 4 * 150, Y = 103 + K % 4 * 22;
			++K;
			const int32 Item = U[I].Slot[S].Item;
			const uint8* It = Data.Item(Item);
			L.Pic((It[0] < 0x15 ? 0x3b : It[0] < 0x20 ? 0x3c : 0x3d) + (U[I].Slot[S].Flag & Slot_Equipped ? 3 : 0), X - 29, Y - 2).Thing = Item;
			L.Text(ItemName(Item), X, Y, S == Selected ? 0xc9 : 0xcd, 66);
			ItemValue(L, It, X + 68, Y + 4, false);
		}
	}

	void FGame::ItemValue(FUiLayer& L, const uint8* It, int32 X, int32 Y, bool bShop)
	{
		const int32 Kind = It[0] < 0x15 ? 0x40 : It[0] < 0x20 ? 0x41 : It[0] == 0x20 && It[0xd] == 5 ? 0x42 : It[0] == 0x20 && It[0xd] == 0xb ? 0x43 : 0x29;
		L.Pic(Kind, X, Y + (bShop && Kind == 0x29 ? 2 : 0));
		const int32 At = Kind == 0x40 ? 1 : Kind == 0x41 ? 5 : 0xe;
		if (Kind != 0x29) L.Number((int16)(It[At] | (It[At + 1] << 8)), 3, X + (bShop ? 23 : 25), Y, 0x2a);
	}

	void FGame::StatusSlide(bool bIn, bool bSound)
	{
		FUiLayer* L = &UI.Layers[UI.Layers.Num() - 3];
		for (int32 K = 0; K < 12; ++K)
		{
			const int32 S = bIn ? 11 - K : K;
			if (bSound && (bIn ? S == 11 || S == 5 : S == 0 || S == 7)) Sfx(0, bIn ? 5 : 6);
			L[0].X = S < 6 ? 0 : 96 - 16 * S;
			L[1].Y = S < 3 ? 0 : 48 - 16 * S;
			L[2].Y = S < 6 ? 16 * S : 200;
			Picture();
		}
	}

	void FGame::StatusClose(bool bSound)
	{
		StatusSlide(false, bSound);
		UI.Layers.SetNum(UI.Layers.Num() - 3);
		FaceLayer = RoomLayer;
		Touch();
	}

	void FGame::ViewStatus(int32 I)
	{
		StatusOpen(I, false);
		WaitTalk(false);
		if (SpellList(I, nullptr) != 0)
		{
			Sfx(0, 6);
			FUiLayer& L = UI.Layers.Last();
			for (int32 K = 0; K < 8; ++K) { L.Y = K < 7 ? K * 16 : 200; Picture(); }
			StatusList(I, true, -1);
			Sfx(0, 5);
			for (int32 K = 6; K >= 0; --K) { L.Y = K * 16; Picture(); }
			WaitTalk(false);
		}
		StatusClose(true);
	}

	int32 FGame::StatusPick(int32 I, bool bSpells, int32 N)
	{
		StatusList(I, bSpells, MenuSel);
		const uint8 Key = WaitTalk(false);
		StatusList(I, bSpells, -1);                          // the page goes as it came
		int32 To = MenuSel;
		switch (Key)
		{
		case SC_Up: To = MenuSel ? MenuSel - 1 : N - 1; break;
		case SC_Down: To = MenuSel != N - 1 ? MenuSel + 1 : 0; break;
		case SC_Left: if (MenuSel < 4) return 0; To = MenuSel - 4; break;
		case SC_Right: if (MenuSel >= N - 4 || (!bSpells && MenuSel > 3)) return 0; To = MenuSel + 4; break;
		case SC_Enter: case SC_Space: return 1;
		case SC_Esc: return -1;
		default: return 0;
		}
		Sfx(0, 0);
		MenuSel = To;
		return 0;
	}

	bool FGame::PickItem(int32 I, bool bUsableOnly)
	{
		TGuardValue<bool> Talk(bSkipTalk, false);            // a choice is not skipped with the talk around it
		StatusOpen(I, false);
		MenuSel = 0;
		int32 R = 0;
		do R = StatusPick(I, false, CountItems(I));
		while (R == 0 || (R == 1 && bUsableOnly && Data.Item(SlotItem(I, MenuSel))[0xd] == 0));
		StatusClose(false);
		return R == 1;
	}

	void FGame::EquipMenu(int32 I)
	{
		StatusOpen(I, false);
		MenuSel = 0;
		while (true)
		{
			const int32 R = StatusPick(I, false, CountItems(I));
			if (R == -1 || CountItems(I) == 0) break;
			if (R == 0 || !CanEquip(I, SlotItem(I, MenuSel))) continue;
			EquipSlot(I, MenuSel);
			RecalcStats(I);
			UI.Layers.SetNum(UI.Layers.Num() - 3);
			StatusBoxes(I, false);
		}
		StatusClose(false);
	}

	void FGame::Heading(FUiLayer& L, EStr Id, int32 Mid, int32 Y, int32 W, uint8 Back)
	{
		// remake: a heading that the original has painted into its picture in Chinese, in the other languages; the new design has none in its picture
		const bool bChinese = Data.Language() <= ELang::ZhHans;
		if (!bChinese)
		{
			FUiItem& Old = L.Add(FUiItem::Fill, Mid - W / 2, Y + 1);
			Old.W = W;
			Old.H = 15;
			Old.Colour = Back;
			Old.Only = 1;
		}
		const FString S = T(Id);
		L.Text(S, Mid - Data.TextWidth(S) / 2, Y, 0xa9).Only = bChinese ? 2 : 0;
	}

	// ------------------------------------------------------------------ the whole field
	void FGame::Overview()
	{
		const int32 First = UI.Layers.Num(), Aims = 0x255 + Stage * 2;
		MapFrame(false, false);
		auto Lines = [&](FUiLayer& L, int32 Index, int32 Y)
		{
			TArray<FString> Rows;
			SysText(Index).ParseIntoArray(Rows, TEXT("\n"), false);
			for (int32 K = 0; K < Rows.Num(); ++K) L.Text(Rows[K], 80, Y + K * LineH, 0xcd, 160);
		};
		FUiLayer& Goals = Layer();
		Goals.Pic(0x86, 75, 37);
		Heading(Goals, EStr::WinIf, 160, 42, 80, 0x4a);
		Heading(Goals, EStr::LoseIf, 160, 96, 80, 0x4a);
		Lines(Goals, Aims, 61);
		Lines(Goals, Stage == 0x10 && !RosterHas(0x12) ? Aims - 1 : Aims + 1, 116);
		FUiLayer& Top = Layer();
		Top.Pic(0x85, 109, 19);
		Top.Number(Stage + 1, 2, 143, 24, 0x2a);
		Top.Number(Turn, 3, 188, 24, 0x2a);
		FUiLayer& Count = Layer();
		Count.Pic(0x87, 75, 155);
		Count.Number(CountSide(Side_Enemy), 2, 120, 159, 0x2a);
		Count.Number(CountSide(Side_Player), 2, 182, 159, 0x2a);
		Count.Number(CountSide(Side_Ally), 2, 228, 159, 0x2a);
		FUiLayer& Money = Layer();
		Money.Pic(0x88, 129, 172);
		Money.Number(Gold, 8, 140, 176, 0x1f);
		auto Step = [&](int32 I, int32 From)                 // picture 0 .. 11 of its way in or out
		{
			FUiLayer* L = &UI.Layers[First];
			L[0].X = I < 5 ? (4 - I) * From : 0;
			L[1].Y = I < 3 ? -200 : I < 8 ? (I - 7) * 6 : 0;
			L[2].Y = I < 6 ? 200 : I < 10 ? (9 - I) * 9 : 0;
			L[3].Y = I < 9 ? 200 : (12 - I) * 4;
			Picture();
		};
		for (int32 I = 0; I < 12; ++I) Step(I, 50);
		UI.Layers.Last().Y = 0;
		WaitKey(EWait::Overview, [&]() { MapFrame(false, false); });
		FlushKeys();
		for (int32 I = 11; I >= 0; --I) Step(I, -50);
		UI.Layers.SetNum(First);
		FlushKeys();
		Touch();
	}

	void FGame::Minimap()
	{
		const int32 S = MapH > 40 ? 3 : 4, Far = S == 3 ? 0x380 : 0x280;
		const int32 VX = ScrollX * 0xc00 + ViewW * 0x600, VY = ScrollY * 0xc00 + ViewH * 0x600;
		const int32 First = UI.Layers.Num();
		FUiLayer& L = Layer();
		L.Add(FUiItem::Fill, 0, 0).W = 320;
		L.Items[0].H = 200;
		L.Add(FUiItem::Map, 0, 0);
		auto Zoom = [&](int32 K)
		{
			FUiItem& M = UI.Layers.Last().Items[1];
			M.X = VX + (MapW * 0x600 - VX) * (K + 1) / 8;
			M.Y = VY + (MapH * 0x600 - VY) * (K + 1) / 8;
			M.A = Far * K / 7 + 0x80;
			Picture();
		};
		for (int32 K = 1; K < 8; ++K) Zoom(K);
		FlushKeys();
		int32 Glow = 7, Way = -1, Since = -2;
		WaitKey(EWait::Minimap, [&]()
		{
			if (Tick() - Since < 2) return;
			Since = Tick();
			FUiLayer& M = UI.Layers.Last();
			M.Items.SetNum(2);
			auto Spot = [&](int32 X, int32 Y, int32 Colour)
			{
				FUiItem& I = M.Add(FUiItem::Fill, 160 + X * S - MapW * S / 2, 100 + Y * S - MapH * S / 2);
				I.W = I.H = S - 1;
				I.Colour = (uint8)Colour;
			};
			for (int32 I = 0; I < NU; ++I)
				if (!IsGone(I) && U[I].Type != 0x79 && U[I].Race != 10) Spot(U[I].X, U[I].Y, Data.Exe.U8(0x44208a + U[I].Side * 4) + Glow);
			Spot(CurX, CurY, 0x18 + Glow);
			Glow += Way;
			if (Glow < 0 || Glow > 7) { Way = -Way; Glow += Way; }
		});
		UI.Layers.Last().Items.SetNum(2);
		for (int32 K = 6; K > 0; --K) Zoom(K);
		UI.Layers.SetNum(First);
		Redraw();
	}
}
