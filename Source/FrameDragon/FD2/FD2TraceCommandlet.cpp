#include "FD2TraceCommandlet.h"
#include "FD2Game.h"
#include "FD2Gfx.h"
#include "FD2Audio.h"
#include "Async/Async.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformStackWalk.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"

namespace
{
	using FD2::FUiItem;

	// Plays the layers of FD2Ui.h, the battle screen, films and the title into the bytes of the original's screen; Mask tells what they cover (all but the map).
	class FUiCanvas
	{
	public:
		FD2::FIndexed Out;

		void Play(FD2::FGame& G)
		{
			Out = FD2::FIndexed();
			Out.Init(320, 200);
			Clip = FIntRect(0, 0, 320, 200);
			if (G.UI.Main != FD2::EPanel::None) for (uint8& M : Out.Mask) M = 255;
			if (G.UI.Main == FD2::EPanel::Battle && G.UI.Battle.bScene) Battle(G);
			else if (G.UI.Main == FD2::EPanel::Cinema) Cinema(G);
			else if (G.UI.Main == FD2::EPanel::Title)
			{
				Draw(Image(G.Data, FUiItem::Pic, 7, 0), 0, 0);
				for (int32 K = 0; K < G.UI.TitleMenu.Num() - 1; ++K) Draw(Image(G.Data, FUiItem::Pic, 7, 1 + K * 2 + (G.UI.TitleSel == K)), 129, 164 + K * 9);
			}
			else if (G.UI.Main == FD2::EPanel::None && G.UI.MapFx.Layers > 1) Play(G, G.UI.Panel);
			for (const FD2::FUiLayer& L : G.UI.Layers) Play(G, L);
			const FD2::FUIState::FZoom& Z = G.UI.Zoom;
			if (Z.Step == 0x80) return;
			const FD2::FIndexed Whole = Out;
			for (int32 K = 0; K < 320 * 200; ++K)
			{
				const int32 X = Z.X + (K % 320 - 160) * Z.Step, Y = Z.Y + (K / 320 - 100) * Z.Step;
				Out.Px[K] = X >= 0 && X < 0xa000 && Y >= 0 && Y < 0x6400 ? Whole.Px[Y / 128 * 320 + X / 128] : 0;
				Out.Mask[K] = 255;
			}
		}

	private:
		TMap<uint64, FD2::FIndexed> Images;
		TArray<uint8> Icons;
		TArray<FD2::FIndexed> Tiles;
		int32 TileSet = -1;
		FIntRect Clip;
		TMap<int32, FD2::FAnim> Anims;       // FIGANI entries, those of FDOTHER + 0x1000
		FD2::FArchive Bg, Tai;
		TArray<TArray<uint8>> Luts;          // FDOTHER[3]
		FD2::FAfmPlayer Film;
		int32 FilmIndex = -1, FilmFrame = -1;

		const FD2::FAnimFrame* Frame(const FD2::FData& Data, bool bFx, int32 Entry, int32 I)
		{
			const int32 Key = bFx ? Entry + 0x1000 : Entry;
			if (!Anims.Contains(Key)) FD2::Gfx::Anim(bFx ? Data.Other.Entry(Entry) : Data.Figani.Entry(Entry), Anims.Add(Key));
			return Anims[Key].Frames.IsValidIndex(I) ? &Anims[Key].Frames[I] : nullptr;
		}

		// all in the colour Paint, or above 0xff in its ramp: shade shift << 8 | first colour
		void Put(const FD2::FAnimFrame* F, int32 DX, int32 DY, int32 Paint = 0)
		{
			if (!F) return;
			for (int32 K = 0; K < F->Img.Px.Num(); ++K)
				if (F->Img.Mask[K]) Dot(DX + F->X + K % F->Img.W, DY + F->Y + K / F->Img.W, Paint > 0xff ? (Paint & 0xff) + ((F->Img.Px[K] & 7) + (Paint >> 8) & 7) : Paint ? Paint : F->Img.Px[K]);
		}

		void Battle(FD2::FGame& G)
		{
			const FD2::FBattleUI& B = G.UI.Battle;
			if (Luts.Num() == 0)
			{
				Bg.Load(G.Data.Dir() / TEXT("BG.DAT"));
				Tai.Load(G.Data.Dir() / TEXT("TAI.DAT"));
				FD2::Gfx::Lmi(G.Data.Other.Entry(3), Luts);
			}
			auto Back = [&](const FD2::FArchive& Arc, int32 Id, int32 X, int32 Y, int32 Lut)
			{
				FD2::FIndexed Img;
				if (Id < 0 || !FD2::Gfx::Single(Arc.Entry(Id), Img, true)) return;
				if (Luts.IsValidIndex(Lut)) for (uint8& C : Img.Px) C = Luts[Lut][C];
				Draw(Img, X, Y);
			};
			Back(Bg, B.Bg, B.SceneDX, 50 + B.SceneDY, B.BgLut);
			Back(Tai, B.Platform, B.SceneDX + 164 + B.PlatformDX, 157 + B.SceneDY, B.BgLut);
			FD2::FUiLayer Panels;
			if (B.PanelLow >= 0) G.UnitPanel(Panels, G.U[B.PanelLow], B.SceneDX, 154 + B.SceneDY);
			if (B.PanelHigh >= 0) G.UnitPanel(Panels, G.U[B.PanelHigh], B.SceneDX + 171, 4 + B.SceneDY);
			Play(G, Panels);
			Clip = FIntRect(0, 0, 320, 200);
			for (int32 Under = 1; Under >= 0; --Under)
			{
				for (int32 K = 0; K < B.NumFx; ++K)
					if (B.Fx[K].bUnder == (Under != 0)) Put(Frame(G.Data, true, B.Fx[K].Entry, B.Fx[K].Frame), B.SceneDX + B.Fx[K].X, B.Fx[K].Y);
				for (int32 K = 0; K < B.NumFigs && Under; ++K)
				{
					const FD2::FBattleFig& F = B.Figs[K];
					Put(Frame(G.Data, false, F.Entry, F.Frame), B.SceneDX + F.DX, F.DY, F.Flash ? F.Flash : F.bSolid ? 0x21 : 0);
				}
			}
			Back(Bg, B.Streak, B.StreakDX, 50 + B.SceneDY, -1);
		}

		void Cinema(FD2::FGame& G)
		{
			const FD2::FCinemaUI& C = G.UI.Cinema;
			if (C.Afm >= 0)
			{
				if (C.Afm != FilmIndex || C.Frame < FilmFrame)
				{
					FilmIndex = Film.Open(G.Data.Ani.Entry(C.Afm), nullptr) ? C.Afm : -1;
					FilmFrame = -1;
				}
				while (FilmFrame < C.Frame && Film.Next()) ++FilmFrame;
				for (int32 K = 0; K < Film.Screen().Num(); ++K) Dot(K % Film.Width(), K / Film.Width(), Film.Screen()[K]);
			}
			else if (C.Picture >= 0) Draw(Image(G.Data, FUiItem::Pic, C.Picture, -1), 0, 0);
			else for (int32 K = 0; K < 5 && C.ScrollRow >= 0; ++K) Draw(Image(G.Data, FUiItem::Pic, 0x45 + K, -1), 0, K * 147 - C.ScrollRow);
		}

		void Dot(int32 X, int32 Y, uint8 C)
		{
			if (!Clip.Contains(FIntPoint(X, Y))) return;
			Out.Px[Y * 320 + X] = C;
			Out.Mask[Y * 320 + X] = 255;
		}

		void Fill(int32 X, int32 Y, int32 W, int32 H, uint8 C)
		{
			for (int32 K = 0; K < W * H; ++K) Dot(X + K % W, Y + K / W, C);
		}

		void Draw(const FD2::FIndexed& Img, int32 X, int32 Y, bool bMirror = false, bool bGrey = false)
		{
			for (int32 K = 0; K < Img.Px.Num(); ++K)
				if (Img.Mask[K]) Dot(X + (bMirror ? Img.W - 1 - K % Img.W : K % Img.W), Y + K / Img.W, bGrey ? (Img.Px[K] & 7) + 0x18 : Img.Px[K]);
		}

		const FD2::FIndexed& Image(const FD2::FData& Data, int32 Kind, int32 A, int32 B, bool bClear = false)
		{
			const uint64 Key = (uint64)Kind << 40 | (uint64)bClear << 32 | (uint64)A << 16 | (uint16)B;
			if (const FD2::FIndexed* Found = Images.Find(Key)) return *Found;
			FD2::FIndexed& Img = Images.Add(Key);
			if (Kind == FUiItem::Pic && B < 0) FD2::Gfx::Single(Data.Other.Entry(A), Img, true);
			else if (Kind == FUiItem::Pic) FD2::Gfx::Item(Data.Other.Entry(A), B, Img, true, bClear);
			else if (Kind == FUiItem::Face)
			{
				const TArray<uint8> D = Data.Dato.Entry(A);
				const TArray<uint32> T = FD2::Gfx::U32Table(D);
				if (T.IsValidIndex(B)) FD2::Gfx::Pcx(D, (int32)T[B], Img, false);
			}
			else
			{
				if (Icons.Num() == 0) FFileHelper::LoadFileToArray(Icons, *(Data.Dir() / TEXT("FDICON.B24")));
				const uint8* P = &Icons[6 + (A * 12 + B) * 4];
				FD2::Gfx::Rle(Icons, P[0] | P[1] << 8 | P[2] << 16 | P[3] << 24, Img, 24, 24);
			}
			if (!Img.IsValid()) UE_LOG(LogTemp, Error, TEXT("FD2Trace: no picture %d %d %d"), Kind, A, B);
			return Img;
		}

		void Play(FD2::FGame& G, const FD2::FUiLayer& L)
		{
			const FD2::FData& Data = G.Data;
			const FIntPoint Cell(4 + 24 * G.CurSX, 4 + 24 * G.CurSY);
			const FVector2D O = L.Origin(FVector2D(Cell));
			const int32 Idle = G.FrameB == 3 ? 1 : G.FrameB;
			if (TileSet != G.TileSet) FD2::Gfx::Tileset(Data.Shape.Entry((TileSet = G.TileSet) * 2), Tiles);
			for (const FUiItem& I : L.Items)
			{
				if (I.Only == 2) continue;
				Clip = L.Clip;
				const int32 X = (int32)O.X + I.X, Y = (int32)O.Y + I.Y;
				switch (I.Kind)
				{
				case FUiItem::Box: Play(G, L.Pieces(I)); break;
				case FUiItem::Pic:
				{
					const FD2::FIndexed& Img = Image(Data, I.Kind, I.A, I.B, I.bClear);
					if (I.H) Clip.Clip(FIntRect(X, Y, X + Img.W, Y + I.H));
					for (int32 K = 0; K < FMath::Max(I.W, 1); ++K) Draw(Img, X + K * Img.W, Y - I.Row);
					break;
				}
				case FUiItem::Face: Draw(Image(Data, I.Kind, I.A, I.B), X, Y, I.bMirror); break;
				case FUiItem::Unit: Draw(Image(Data, FUiItem::Unit, I.A, I.B ? I.B - 1 : Idle), X, Y, false, I.bGrey); break;
				case FUiItem::Figure:
				{
					const FD2::FUnit& W = G.U[I.A];
					Draw(Image(Data, FUiItem::Unit, W.Figure(), W.Dir * 3 + (W.Status[4] ? 0 : Idle)), Cell.X + (W.X - G.CurX) * 24, Cell.Y + (W.Y - G.CurY) * 24 - 6, false, (W.Flags & FD2::UF_Acted) != 0);
					break;
				}
				case FUiItem::Ground: Draw(Tiles[G.CellInfo(I.A, I.B).Tile], X, Y); break;
				case FUiItem::Fill: Fill(X, Y, I.W, I.H, I.Colour); break;
				case FUiItem::Frame: Put(Frame(Data, true, I.A, I.B), X, Y); break;
				case FUiItem::Battler: Put(Frame(Data, false, I.A, I.B), X, Y); break;
				case FUiItem::Map:
					Clip = FIntRect(4, 4, 316, 196);
					for (int32 K = 0; K < 312 * 192; ++K)
					{
						const int32 MX = I.X + (K % 312 - 156) * I.A, MY = I.Y + (K / 312 - 96) * I.A;
						if (MX >= 0 && MY >= 0 && MX < G.MapW * 0xc00 && MY < G.MapH * 0xc00)
							Dot(4 + K % 312, 4 + K / 312, Tiles[G.CellInfo(MX / 0xc00, MY / 0xc00).Tile].Px[MY % 0xc00 / 128 * 24 + MX % 0xc00 / 128]);
					}
					break;
				case FUiItem::Text:
				{
					int32 At = X, W = 0;
					for (const TCHAR C : I.S)
					{
						const uint8* Rows = Data.Glyph(C, W);
						if (I.B) Fill(At, Y, W, 16, (uint8)I.B);
						for (int32 Pass = 0; Pass < 3; ++Pass)
							for (int32 K = 0; K < 16 * W; ++K)
								if ((Rows[K / W * 2] << 8 | Rows[K / W * 2 + 1]) & (0x8000 >> K % W))
									Dot(At + K % W - (Pass == 0), Y + K / W + (Pass < 2), Pass < 2 ? 0x4c : I.Colour);
						At += W;
					}
					break;
				}
				}
			}
		}
	};

	class FTraceHost : public FD2::IHost
	{
	public:
		FUiCanvas Canvas;
		TUniquePtr<FArchive> Shots;  // -Ui=<file>: every picture of the layers: 1 at a key, 2 for no time at all, else 0; size, zlib of colours and mask
		TArray<uint8> LastShot;
		int32 NumShots = 0;
		FString LastLook;
		bool bIntro = false;         // -Intro: the opening and the title belong to it, else the title is over at once

		void Shot(uint8 Kind)
		{
			if (!Shots) return;
			Canvas.Play(*Game);
			TArray<uint8> Raw = Canvas.Out.Px;
			Raw.Append(Canvas.Out.Mask);
			if (Kind != 1 && Raw == LastShot) { Look(); return; }
			++NumShots;
			int32 N = FCompression::CompressMemoryBound(NAME_Zlib, Raw.Num());
			TArray<uint8> Packed;
			Packed.SetNumUninitialized(N);
			FCompression::CompressMemory(NAME_Zlib, Packed.GetData(), N, Raw.GetData(), Raw.Num());
			*Shots << Kind << N;
			Shots->Serialize(Packed.GetData(), N);
			LastShot = MoveTemp(Raw);
			Look();
		}

		// "pic": from now on record <n> is on the screen, this much darker (or lighter: < 0) of 63, this much of the flash of 40, in this palette of FDOTHER
		void Look()
		{
			const FD2::FUIState& UI = Game->UI;
			const FD2::FCinemaUI& C = UI.Cinema;
			const int32 Pal = UI.Main == FD2::EPanel::Battle ? UI.Battle.Pal : UI.Main == FD2::EPanel::Title ? 8 : UI.Main != FD2::EPanel::Cinema ? 0
				: C.Afm >= 0 ? C.Pal : C.Picture >= 0 ? C.PicPal : C.ScrollRow < 0 ? 0 : C.bLightning ? 0x66 : 0x65;
			const FString Now = FString::Printf(TEXT("%d %d %d %d"), NumShots, FMath::RoundToInt(UI.Fade * 63) + FMath::Max(0, UI.Phase.Mosaic - 1), FMath::RoundToInt(UI.Flash.A * 40), Pal);
			if (Now == LastLook) return;
			LastLook = Now;
			Out.Add(FString::Printf(TEXT("pic %.4f %s"), Clock, *Now));
		}

		bool AtTitle() const { return !bIntro && Game->UI.Main == FD2::EPanel::Title; }

		FD2::FGame* Game = nullptr;
		TArray<FString> Keys, Out;   // key lines: kind, scan code, random seed of the original at that moment, what is changed in the game then (cmp_game.py, poke)
		TArray<uint8> Save;          // -Save=<file>
		int32 TitleSel = 0;          // -Title=<n>: 1 a saved chapter
		int32 Idle = 2;              // -Idle=<n>: a key comes with this clock tick
		double Clock = 0;            // s; nothing but Wait moves it
		double Asked = 0;            // when the game began to wait for the present key
		int32 Next = 0;
		bool bAwaiting = false;

		virtual void Wait(double Seconds) override
		{
			if (AtTitle()) { Game->Clock -= Seconds / FD2::TickTime; return; }
			if (!bAwaiting && Seconds > 0) Out.Add(FString::Printf(TEXT("wait %.4f %d"), Clock, FMath::RoundToInt32(Seconds * 1000)));
			Shot(Seconds > 0 ? 0 : 2);
			Clock += Seconds;
		}
		virtual void WaitForKey() override {}
		virtual bool KeyHit() override { return bAwaiting && (AtTitle() || Clock - Asked > (Idle - 0.2) * FD2::TickTime); }
		virtual void FlushKeys() override {}
		virtual double Now() override { return Clock; }
		int32 Song = -2;             // the original's trace names a song once
		virtual void OnMusic(int32 Id, int32 Loops) override { if (Id != Song) Out.Add(FString::Printf(TEXT("music %.4f %d %d"), Clock, Id, Loops)); Song = Id; }
		virtual void OnSfx(int32 Entry, int32 Id, int32 Channel, int32 Loops) override { if (Id >= 0) Out.Add(FString::Printf(TEXT("sfx %.4f %d %d %d"), Clock, Entry, Id, Channel)); }
		virtual bool ReadSave(TArray<uint8>& Buf) override { Buf = Save; return Save.Num() > 0; }
		virtual bool WriteSave(const TArray<uint8>& Buf) override { Save = Buf; return true; }
		virtual void SetLanguage(FD2::ELang) override {}
		virtual void SetAwaitingInput(bool bOn) override { bAwaiting = bOn; if (bOn) Asked = Clock; }
		virtual bool SkipIntro() override { return !bIntro; }

		virtual uint16 ReadKey() override
		{
			const FD2::FUIState& UI = Game->UI;
			if (AtTitle())
			{
				if (Next > 0) throw FD2::FQuit();   // the game is over
				if (UI.TitleSel < TitleSel) return FD2::SC_Down << 8;
				// emu_game.py answers the title as soon as the program has started
				Clock = FMath::FloorToDouble(Clock / FD2::TickTime) * FD2::TickTime;
				Game->Clock = FMath::FloorToDouble(Game->Clock);
				Game->FrameTick = Game->Tick();
				return FD2::SC_Enter << 8 | '\r';
			}
			static const TCHAR* Kinds[] = { TEXT("none"), TEXT("field"), TEXT("range"), TEXT("target"), TEXT("talk"), TEXT("menu"), TEXT("yesno"), TEXT("overview"),
				TEXT("minimap"), TEXT("title"), TEXT("slots"), TEXT("town"), TEXT("shop"), TEXT("roster") };
			const TCHAR* Kind = Kinds[(int32)UI.Waiting];
			checkf(!Game->bSkipTalk || UI.Waiting == FD2::EWait::YesNo, TEXT("talk is still skipped at a key of kind %s"), Kind);
			// a key comes with the second clock tick, as in emu_game.py
			Clock = (FMath::FloorToDouble(Asked / FD2::TickTime + 1e-3) + Idle) * FD2::TickTime;
			Game->Clock = FMath::FloorToDouble(Game->Clock + 1e-3);
			Shot(1);
			TArray<FString> K;
			if (Keys.IsValidIndex(Next)) Keys[Next].ParseIntoArrayWS(K);
			if (K.Num() > 3) Game->Poke(K[3]);
			State(FString::Printf(TEXT("key %.4f %s %s"), Clock, Kind, K.Num() ? *K[1] : TEXT("-1")));
			++Next;
			if (K.Num() < 3) throw FD2::FQuit();
			Game->Seed = (uint16)FCString::Atoi(*K[2]);
			const uint8 Scan = (uint8)FCString::Atoi(*K[1]);
			return Scan << 8 | (Scan == FD2::SC_Enter ? '\r' : Scan == FD2::SC_Space ? ' ' : Scan == FD2::SC_Esc ? 27 : 0);
		}

		void State(const FString& Head)
		{
			const FD2::FGame& G = *Game;
			auto Hex = [](const void* P, int32 N) { return N > 0 ? BytesToHex((const uint8*)P, N) : FString(TEXT("-")); };
			Out.Add(FString::Printf(TEXT("%s stage=%d turn=%d gold=%d nu=%d roster=%d scrollx=%d scrolly=%d curx=%d cury=%d mode=%d result=%d exp=%d sel=%d event=%d steps=%d seed=%d idle=%d toggle=%d phase=%d water=%d "),
				*Head, G.Stage, G.Turn, G.Gold, G.NU, G.NumRoster, G.ScrollX, G.ScrollY, G.CurX, G.CurY, G.CursorMode, G.Result, G.ExpGain, G.MenuSel, G.PendingEvent, G.StepCount, G.Seed, G.FrameB, G.Toggle, G.RangePhase, G.Water)
				+ TEXT("units=") + Hex(G.U, G.U ? sizeof(FD2::FUnit) * FMath::Min(G.NU, G.U == G.BattleUnits ? FD2::MaxUnits : FD2::MaxRoster) : 0) + TEXT(" party=") + Hex(G.RosterUnits, sizeof(FD2::FUnit) * G.NumRoster)
				+ TEXT(" field=") + Hex(G.State, sizeof(G.State)) + TEXT(" flags=") + Hex(G.Flags32, sizeof(G.Flags32)) + TEXT(" map=") + Hex(G.Map.GetData(), G.Map.Num()));
		}
	};
}

// -Music=<script> -Out=<file>: every register write of the music player ("tick register value"), for the scripts of tools/emu_music.py:
// p<song>x<loops> play, s fade out, v<0|127> switch of the options, w<ticks> wait; joined with '+'
static int32 TraceMusic(const FD2::FData& Data, const FString& Script, const FString& OutFile)
{
	TArray<uint8> Lib;
	FFileHelper::LoadFileToArray(Lib, *(Data.Dir() / TEXT("SAMPLE.OPL")));
	FD2::FMusicSynth Synth(44100, Lib);
	FD2::FSfxMixer Mixer;
	TArray<FString> Out, Steps;
	int32 Now = 0;
	Synth.OnReg = [&](int32 R, uint8 V) { Out.Add(FString::Printf(TEXT("%d %03x %02x"), Now, R, V)); };
	Script.ParseIntoArray(Steps, TEXT("+"));
	for (const FString& S : Steps)
	{
		const int32 N = FCString::Atoi(*S + 1);
		if (S[0] == 'w') for (int32 I = 0; I < N; ++I) { ++Now; Synth.Tick(); }
		else if (S[0] == 'e')
		{
			TArray<FString> V;                   // e<bank>.<sample>.<channel>.<times>
			S.Mid(1).ParseIntoArray(V, TEXT("."));
			const TArray<uint8> Bank = Data.Other.Entry(FCString::Atoi(*V[0]));
			Mixer.Play(FCString::Atoi(*V[2]), FD2::BankSample(Bank, FCString::Atoi(*V[1])), FCString::Atoi(*V[3]));
		}
		else if (S[0] == 'b') for (int32 I = 0; I < N; ++I)
		{
			TArray<int16> Pcm;                   // one buffer of the original: 2048 samples of 8 bits at 22050 Hz
			Pcm.SetNumUninitialized(2048 * 4 * 2);
			Mixer.Render(Pcm.GetData(), 2048 * 4);
			FString& Line = Out.AddDefaulted_GetRef();
			for (int32 K = 0; K < 2048; ++K) Line += FString::Printf(TEXT("%02x"), (Pcm[(K * 4 + 3) * 2] >> 8) + 128);
		}
		else if (S[0] == 's') Synth.SetVolume(0, 4000);
		else if (S[0] == 'v') Synth.SetVolume(N, 1000);
		else
		{
			FString Song, Loops;
			S.Mid(1).Split(TEXT("x"), &Song, &Loops);
			Synth.Start(Data.Music.Entry(N), FCString::Atoi(*Loops));
			if (N != 0x10 && N != 0x11) Synth.SetVolume(0, 0);
			Synth.SetVolume(127, 2000);
		}
	}
	return FFileHelper::SaveStringArrayToFile(Out, *OutFile) ? 0 : 1;
}

int32 UFD2TraceCommandlet::Main(const FString& Params)
{
	FString KeyFile, OutFile, UiFile, Error;
	FTraceHost Host;
	FD2::FData Data;
	check(FD2::Particles(TEXT("약초은(는) 단검은(는) 용사(으)로 영웅(으)로 활(으)로 30을(를) 5을(를) 솔이(가)")) == TEXT("약초는 단검은 용사로 영웅으로 활로 30을 5를 솔이"));
	FString Script;
	if (FParse::Value(*Params, TEXT("Music="), Script) && FParse::Value(*Params, TEXT("Out="), OutFile)) return Data.Load(FD2::FindGameDir(), Error) ? TraceMusic(Data, Script, OutFile) : 1;
	if (!FParse::Value(*Params, TEXT("Keys="), KeyFile) || !FParse::Value(*Params, TEXT("Out="), OutFile) || !FFileHelper::LoadFileToStringArray(Host.Keys, *KeyFile))
	{
		UE_LOG(LogTemp, Error, TEXT("FD2Trace: -Keys=<file> -Out=<file>"));
		return 1;
	}
	if (!Data.Load(FD2::FindGameDir(), Error))
	{
		UE_LOG(LogTemp, Error, TEXT("FD2Trace: %s"), *Error);
		return 1;
	}
	const bool bUser = FParse::Param(*Params, TEXT("User"));   // as the user plays: Korean, talk can be skipped (fuzz.py)
	if (bUser) Data.SetLanguage(FD2::ELang::Ko);
	const TUniquePtr<FD2::FGame> Game = MakeUnique<FD2::FGame>(Data, Host);
	Host.Game = Game.Get();
	FString SaveFile;
	if (FParse::Value(*Params, TEXT("Save="), SaveFile)) FFileHelper::LoadFileToArray(Host.Save, *SaveFile);
	FParse::Value(*Params, TEXT("Title="), Host.TitleSel);
	FParse::Value(*Params, TEXT("Idle="), Host.Idle);
	Host.bIntro = FParse::Param(*Params, TEXT("Intro"));
	if (FParse::Value(*Params, TEXT("Ui="), UiFile)) Host.Shots.Reset(IFileManager::Get().CreateFileWriter(*UiFile));
	Game->DrawTime = 0;
	Game->bMaySkip = bUser;
	if (bUser) Async(EAsyncExecution::Thread, [Me = FPlatformTLS::GetCurrentThreadId(), &Host]()   // a game that asks for no key for 40 s: say where it is
	{
		for (int32 Last = -1; Host.Next != Last; FPlatformProcess::Sleep(40.f)) Last = Host.Next;
		static ANSICHAR Text[1 << 16];
		FPlatformStackWalk::ThreadStackWalkAndDump(Text, sizeof(Text), 0, Me);
		UE_LOG(LogTemp, Error, TEXT("FD2Trace: no key %d for 40 s\n%hs"), Host.Next, Text);
		GLog->Flush();
		FPlatformMisc::RequestExitWithStatus(true, 5);
	});
	try { Game->Main(); }
	catch (const FD2::FQuit&) {}
	return FFileHelper::SaveStringArrayToFile(Host.Out, *OutFile) ? 0 : 1;
}
