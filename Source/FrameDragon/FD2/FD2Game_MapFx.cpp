// Pictures of spells, items and arrivals on the map. The original draws each effect over one kept picture of the map; here the
// routines set UI.MapFx, which SFD2Overlay draws, and wait.
#include "FD2Game.h"
#include "Misc/CommandLine.h"

namespace FD2
{
	void FGame::FxShow(double Seconds)
	{
		Look();
		Touch();
		// test switch: screenshot of every picture (idle frame 0), its time and sounds in the log
		static const bool bShot = FParse::Param(FCommandLine::Get(), TEXT("FD2FxShot"));
		if (!bShot) { WaitSkippable(Seconds); return; }
		static int32 Shot = 0;
		ResetPhases();
		UE_LOG(LogTemp, Display, TEXT("FD2Fx %04d %.0f ms"), Shot, Seconds * 1000);
		Host.Screenshot(FString::Printf(TEXT("fx_%04d"), Shot++));
		Host.Wait(0.1);
	}

	void FGame::FxEffect(int32 S, int32 N, const uint8* T)
	{
		// sounds in the middle of an effect: spell, picture, sample
		static const uint8 More[][3] = { { 8, 3, 10 }, { 8, 6, 10 }, { 9, 15, 15 }, { 9, 19, 15 }, { 0x12, 4, 7 }, { 0x13, 3, 8 }, { 0x13, 6, 8 }, { 0x16, 7, 3 }, { 0x19, 3, 5 }, { 0x19, 6, 5 } };
		FMapFxUI& Fx = UI.MapFx;
		Redraw(0);
		Fx.Targets = TArray<uint8>(T, N);
		const int32 First = Data.Exe.U8(0x441f33 + S), Count = Data.Exe.U8(0x441f54 + S), Start = Data.Exe.U8(0x441f75 + S);
		for (int32 I = 0; I < Count; ++I)
		{
			Fx.Picture = First + I;
			if (I == 0 && Start != 0) Sfx(2, Start);
			for (const auto& M : More) if (M[0] == S && M[1] == I) Sfx(2, M[2]);
			FxShow(ToTick(1));
		}
		Fx = FMapFxUI();
		Redraw(0);
	}

	void FGame::FxBlink(int32 N, const uint8* T)
	{
		FMapFxUI& Fx = UI.MapFx;
		Sfx(2, 1);
		Fx.Targets = TArray<uint8>(T, N);
		for (int32 I = 0; I < 10; ++I)
		{
			Fx.Paint = I & 1 ? 200 : -1;
			FxShow(ToTick(1));
		}
		Fx = FMapFxUI();
		Touch();
	}

	void FGame::FxRest(const TArray<uint8>& T, double Seconds)
	{
		FMapFxUI& Fx = UI.MapFx;
		Sfx(0, 4);
		Fx.Targets = T;
		Fx.Paint = 200;
		Fx.bTurned = true;
		FxShow(Seconds);
		Fx.Paint = -2;        // then drawn over all that stands before them, until the map is drawn again
		Touch();
	}

	void FGame::FxHpFrame(int32 I, FMapHpFrame& Out) const
	{
		// beside the unit, a little higher when it faces down or left, else a little lower; on the side where the screen has room
		const FUnit& W = U[I];
		const int32 X = (W.X - ScrollX) * 24 + 4, Y = (W.Y - ScrollY) * 24;
		const bool bHigh = W.Dir < 2;
		Out.Unit = I;
		Out.DX = bHigh ? (X + 0x6c > 0x13f ? -0x56 : 0x1c) : (X < 0x56 ? 0x1c : -0x58);
		Out.DY = (bHigh ? (Y < 0x12 ? 5 : -0x12) : (Y + 0x25 < 200 ? 0x16 : 5)) - 4;
	}

	void FGame::FxFlash(FColor C)
	{
		for (int32 I = 0; I < 3; ++I)
		{
			UI.Flash = I & 1 ? FLinearColor::Transparent : FLinearColor::FromSRGBColor(C);
			FxShow(I & 1 ? 0.04 : 0.02);
		}
		UI.Flash = FLinearColor::Transparent;
	}

	void FGame::FxBlow(const uint8* Weapon, int32 D, bool bMiss)
	{
		// pictures and sounds of the weapon's kind; the struck one is yellow in the first (colour 64: the line pitch again, here 320) and then
		// stands in front of everything until the map is drawn again
		const uint8* Blow = Data.WeaponAnim(Weapon[0]);
		FMapFxUI& Fx = UI.MapFx;
		Fx.Targets = { (uint8)D };
		Fx.Lift = 4;
		Fx.bTurned = true;
		for (int32 I = 0; I < Blow[0]; ++I)
		{
			const uint8 Sound = Blow[I * 2 + 2];
			if (Sound != 0xff) Sfx(0x40, bMiss ? 4 : Sound);
			if (!bMiss) Fx.Paint = I == 0 ? 64 : -2;
			Fx.Picture = Blow[I * 2 + 1];
			FxShow(0.08);
		}
		Fx.Picture = -1;
		if (Fx.Paint == -1) Fx.Targets.Reset();
	}

	void FGame::FxRamp(int32 S, int32 N, const uint8* T)
	{
		FMapFxUI& Fx = UI.MapFx;
		Fx.Targets = TArray<uint8>(T, N);
		for (int32 I = 0; I < 10; ++I)
		{
			Fx.Paint = ((8 - (I + 1) % 8) << 8) | Data.Exe.U8(0x442006 + S);   // shade shift 7 6 5 .. 1 0 (= 8) 7 6
			FxShow(ToTick(1));
		}
		Fx = FMapFxUI();
		Touch();
	}

	void FGame::FxLightning(int32 N, const uint8* T)
	{
		FMapFxUI& Fx = UI.MapFx;
		GroundStep(false);
		Fx.Targets = TArray<uint8>(T, N);
		Fx.Layers = 0;
		Fx.bInstead = true;
		for (int32 I = 0; I < 8; ++I)
		{
			Fx.Picture = 0x4a + (I & 1);   // skeleton
			FxShow(0.09);
		}
		Fx = FMapFxUI();
		Redraw(0);
	}

	FLinearColor FGame::SpellGlow(int32 S)
	{
		auto C = [&](uint32 Table) { return (uint8)(Data.Exe.U8(Table + S) * 255 / 63); };
		return FLinearColor::FromSRGBColor(FColor(C(0x441aad), C(0x441ad1), C(0x441af5)));
	}

	void FGame::FxBorder(int32 S)
	{
		const FLinearColor Glow = SpellGlow(S);
		Sfx(2, 0);
		for (int32 I = 0; I < 8; ++I)
		{
			UI.MapFx.Back = I & 1 ? FLinearColor::Black : Glow;
			FxShow(ToTick(1));
		}
		UI.MapFx = FMapFxUI();
	}

	void FGame::FxCircle(int32 I, int32 R, int32 DR)
	{
		FMapFxUI& Fx = UI.MapFx;
		GroundStep(false);
		Fx.Layers = 1;
		Fx.LightX = U[I].X * 24 + 12;
		Fx.LightY = U[I].Y * 24 + 18;
		for (int32 K = 0; K < 10; ++K)
		{
			Fx.Light = K;
			Fx.LightR = R + K * DR;
			UnitStep();
			FxShow(DrawTime);
		}
		Fx = FMapFxUI();
		Redraw(0);
	}

	void FGame::FxPillar(int32 X, int32 Y, int32 R, int32 DR, bool bFade)
	{
		FMapFxUI& Fx = UI.MapFx;
		Sfx(2, 0xb);
		GroundStep(false);
		Fx.Layers = 1;
		Fx.Beam = 0;
		Fx.LightX = X * 24 + 12;
		Fx.LightY = Y * 24 + 16;
		for (int32 K = 0; K < 9; ++K)
		{
			Fx.Light = 9 - K;
			Fx.LightR = R + K * DR;
			UnitStep();
			FxShow(0.005 + DrawTime);
		}
		if (!bFade) return;   // the story's light stays until the caller is done with it
		Delay(200);
		for (int32 K = 3; K < 10; ++K)
		{
			Fx.Light = K;
			UnitStep();
			FxShow(0.005 + DrawTime);
		}
		Fx = FMapFxUI();
		Redraw(0);
		Delay(200);
	}

	void FGame::FxQuake()
	{
		FMapFxUI& Fx = UI.MapFx;
		UnitStep();
		Fx.Layers = 0;
		for (int32 I = 0; I < 60; ++I)
		{
			if (I < 43 && I % 6 == 0) Sfx(2, 0xd);
			Fx.Quake = I % 4 == 3 ? 1 : I % 4;
			FxShow(0.01);          // only a copy to the screen here, drawn before
		}
		Fx = FMapFxUI();
		Redraw(0);
	}

	bool FGame::FxSeen(int32 I) const
	{
		// numbers only over people inside the window; with none of them there is no wait either
		const FUnit& W = U[I];
		return W.X >= ScrollX && W.X < ScrollX + ViewW && W.Y >= ScrollY - 1 && W.Y <= ScrollY + ViewH;
	}

	void FGame::FxNumber(int32 I, int32 V, int32 Zero)
	{
		if (!FxSeen(I)) return;
		const FString S = FString::FromInt(V);
		for (int32 K = 0; K < FMath::Min(S.Len(), 4); ++K)
		{
			const int32 Slot = 4 - FMath::Min(S.Len(), 4) + K;
			Digits.Add({ (uint8)I, (uint8)Slot, (uint8)(Slot * 5 + 2), (uint8)(Zero + S[K] - '0') });
		}
	}

	void FGame::FxMiss(int32 I)
	{
		if (!FxSeen(I)) return;
		static const uint8 X[4] = { 2, 8, 12, 17 }, Glyph[4] = { 0x74, 0x75, 0x76, 0x76 };
		for (int32 K = 0; K < 4; ++K) Digits.Add({ (uint8)I, (uint8)K, X[K], Glyph[K] });
	}

	void FGame::FxNumbers()
	{
		Redraw(0);
		FMapFxUI& Fx = UI.MapFx;
		if (Digits.Num() == 0) return;
		Fx.Numbers = MoveTemp(Digits);
		for (Fx.Hop = 0; Fx.Hop < 22; ++Fx.Hop) FxShow(0.002 + DrawTime);
		Fx.Hop = 21;
		Delay(500);                                          // they stay until the map is drawn again (GroundStep)
	}

	void FGame::Teleport(int32 I, int32 X, int32 Y, int32 FromX, int32 FromY)
	{
		FMapFxUI& Fx = UI.MapFx;
		GroundStep(false);
		Fx.bCutIn = X == FromX && Y == FromY;
		Fx.Layers = 1;
		Fx.SealX = FromX;
		Fx.SealY = FromY;
		for (int32 K = 0; K < 11; ++K)
		{
			Fx.Seal = 0x72 + K;
			UnitStep();
			FxShow(ToTick(1));
		}
		Sfx(0x51, Fx.bCutIn ? 1 : 0);
		Fx.LightX = CurX * 24 + 12;
		Fx.LightY = CurY * 24 + 15;
		Fx.LightR = 0xb;
		for (int32 K = 5; K >= 0; --K)
		{
			Fx.Light = Fx.Beam = K;
			UnitStep();
			FxShow(0.01 + DrawTime);
		}
		WaitTick(2);
		if (Fx.bCutIn) { U[I].X = (uint8)X; U[I].Y = (uint8)Y; }
		Fx.CutUnit = I;
		for (Fx.CutRows = FromY == ScrollY ? 7 : 1; Fx.CutRows <= 24; ++Fx.CutRows) FxShow(0.01);   // in the top row six of them are above the view
		Fx.CutUnit = -1;
		Shiver ^= 1;                                         // everybody was drawn once more before that, out of sight
		U[I].X = (uint8)X;
		U[I].Y = (uint8)Y;
		for (int32 K = 0; K < 10; ++K)
		{
			Fx.Light = K;
			UnitStep();
			FxShow(ToTick(1));
		}
		Fx.Paint = -2;                                       // the last picture stays until the map is drawn again
	}

	void FGame::PhaseBanner(int32 Picture, int32 Ms)
	{
		// both words come together, the map behind them falls into ever larger and darker squares and comes back, the words part again
		FPhaseUI& Ph = UI.Phase;
		Ph.Picture = Picture;
		for (const int32 D : { 100, 75, 50, 25, 0, 1, 0 }) { Ph.Slide = D; FxShow(ToTick(1)); }
		Shade(0.f);
		for (int32 K = 1; K <= 16; ++K) { Ph.Mosaic = K; FxShow(ToTick(1)); }
		FlushKeys();
		Delay(Ms);
		for (int32 K = 17; K > 0; --K) { Ph.Mosaic = K; FxShow(ToTick(1)); }
		UI.MapFx.Layers = 1;                                 // only now the cursor goes
		GroundStep();
		for (const int32 D : { 0, 25, 50, 75, 100 }) { Ph.Slide = D; FxShow(ToTick(1)); }
		UI.Phase = FPhaseUI();
		UI.MapFx = FMapFxUI();
		Touch();
	}

	void FGame::TurnSign()
	{
		FPhaseUI& Ph = UI.Phase;
		UI.MapFx.Layers = 1;
		Ph.SignY = 0x54;
		for (int32 K = 0x53; K <= 0x5b; ++K) { Ph.Sign = K; FxShow(K < 0x5b ? 0.07 : 0.57); }
		for (const int32 D : { 2, 3, 4, 9 }) { Ph.SignY = D * D + 0x58; FxShow(ToTick(1)); }
		UI.Phase = FPhaseUI();
		UI.MapFx = FMapFxUI();
		Redraw(0);
		Delay(200);
	}

	void FGame::SpawnGroupFx(int32 Group)
	{
		FMapFxUI& Fx = UI.MapFx;
		Fx.NewFrom = NU;
		SpawnGroup(Group);
		for (int32 I = Fx.NewFrom; I < NU; ++I) Fx.Targets.Add((uint8)I);
		Fx.Bank = 9;
		for (Fx.Picture = 0; Fx.Picture < 12; ++Fx.Picture)
		{
			if (Fx.Picture == 1) Sfx(0x5f, 0);
			Fx.NewLift = Fx.Picture < 7 ? -1 : Fx.Picture == 7 ? 8 : Fx.Picture == 8 ? 5 : 0;
			if (Fx.Picture == 8 || Fx.Picture == 9) GroundStep();
			FxShow(ToTick(1));
		}
		Fx = FMapFxUI();
		Touch();
	}
}
