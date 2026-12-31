// Combat, experience, drops, magic, items and the status / item / magic menus.
#include "FD2Game.h"
#include "FD2SpellBlit.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace FD2
{
	// ------------------------------------------------------------------ physical attack formula
	bool FGame::DevBlow(const FUnit& P, const FUnit& Q, int32& Dmg) const
	{
		// development menu: true if it decides what the blow does
		if (bDevGuard && Q.Side == 2) { Dmg = 0; return true; }
		if (bDevKill && P.Side == 2 && Q.Side != 2) { Dmg = FMath::Max<int32>(Dmg, Q.HP); return true; }
		return false;
	}

	int32 FGame::AttackOnce(int32 A, int32 D, bool& bMiss)
	{
		FUnit& P = U[A];
		FUnit& Q = U[D];
		int32 AP = (uint16)P.AP, DP = (uint16)Q.DP, HP = Q.HP;
		const int32 HPMax = Q.HPMax;
		const int32 Hit = (uint16)P.HIT, Ev = (uint16)Q.EV;
		int32 LvA = P.Level;
		const int32 LvD = Q.Level;
		const int32 Wp = FindEquipped(A, 0);
		const uint8* It = Data.Item(Wp >= 0 ? SlotItem(A, Wp) : 0);
		const uint8 Special = It ? It[9] : 0;
		const int32 SpecialVal = It ? It[10] : 0;
		if (!IsFlying(A))
		{
			const FCell C = CellInfo(P.X, P.Y);
			AP += Data.Exe.S32(0x441a12 + C.Terrain * 4) * AP / 100;
		}
		if (!IsFlying(D))
		{
			const FCell C = CellInfo(Q.X, Q.Y);
			DP += Data.Exe.S32(0x441a2a + C.Terrain * 4) * DP / 100;
		}
		int32 Crit = Data.Exe.U8(0x4424a8 + P.Class - 1);
		if (Special == 4) Crit += SpecialVal;
		else if (Special == 2 && Rand() % 100 < SpecialVal)
		{
			Q.Status[3] = (uint8)(Rand() % 4 + 2);
			FxFlash(FColor(4, 129, 0));
		}
		int32 Dmg = 0;
		bMiss = Rand() % 100 >= Hit - Ev;
		if (!bMiss)
		{
			if (Rand() % 100 < Crit)
			{
				FxFlash(FColor::White);
				DP /= 2;
			}
			Dmg = (AP - DP) * 9 / 10;
			if (Dmg < 0) Dmg = 0;
			const int32 Var = Dmg / 9;
			if (Var != 0) Dmg += Rand() % Var;
			HP -= Dmg;
			if (HP < 0) HP = 0;
		}
		if (DevBlow(P, Q, Dmg)) { HP = FMath::Max(0, Q.HP - Dmg); bMiss = Dmg == 0; }
		Q.HP = (uint16)HP;
		if (P.Side == 2 && Q.Type > 0x43)
		{
			const uint8* M = Data.Monster(Q.Type - 0x44);
			if ((P.Class > 8 && P.Class < 0x19) || P.Id == 0x1c) LvA += 0x1e;
			ExpGain = LvA ? (int32)((uint32)M[9] * (uint32)LvD / (uint32)LvA) : 0;
			if (HP != 0 && HPMax) ExpGain = ExpGain * Dmg / HPMax;
		}
		return HP;
	}

	void FGame::AttackCalc(int32 A, int32 D, FHit& Out)
	{
		Out = FHit();
		FUnit& P = U[A];
		FUnit& Q = U[D];
		int32 AP = (uint16)P.AP, DP = (uint16)Q.DP, HP = Q.HP;
		const int32 HPMax = Q.HPMax;
		const int32 Hit = (uint16)P.HIT, Ev = (uint16)Q.EV;
		int32 LvA = P.Level;
		const int32 LvD = Q.Level;
		const int32 Wp = FindEquipped(A, 0);
		const uint8* It = Data.Item(Wp >= 0 ? SlotItem(A, Wp) : 0);
		const uint8 Special = It ? It[9] : 0;
		const int32 SpecialVal = It ? It[10] : 0;
		if (!IsFlying(A))
		{
			const FCell C = CellInfo(P.X, P.Y);
			AP += Data.Exe.S32(0x441a12 + C.Terrain * 4) * AP / 100;
		}
		if (!IsFlying(D))
		{
			const FCell C = CellInfo(Q.X, Q.Y);
			DP += Data.Exe.S32(0x441a2a + C.Terrain * 4) * DP / 100;
		}
		int32 Crit = Data.Exe.U8(0x4424a8 + P.Class - 1);
		if (Special == 4) Crit += SpecialVal;
		else if (Special == 2)
		{
			if (Rand() % 100 < SpecialVal)
			{
				Q.Status[3] = (uint8)(Rand() % 4 + 2);
				Out.Poison = 1;
			}
		}
		else if (Special == 3) Out.Double = 1;
		int32 Dmg = 0;
		if (Rand() % 100 < Hit - Ev)
		{
			Out.Miss = 0;
			if (Rand() % 100 < Crit) { DP /= 2; Out.Crit = 1; }
			Dmg = (AP - DP) * 9 / 10;
			if (Dmg < 0) Dmg = 0;
			const int32 Var = Dmg / 9;
			if (Var != 0) Dmg += Rand() % Var;
			HP -= Dmg;
			if (HP < 0) HP = 0;
		}
		if (DevBlow(P, Q, Dmg)) { HP = FMath::Max(0, Q.HP - Dmg); Out.Miss = Dmg == 0; }
		if (P.Side == 2 && Q.Type > 0x43)
		{
			const uint8* M = Data.Monster(Q.Type - 0x44);
			if ((P.Class > 8 && P.Class < 0x19) || P.Id == 0x1c) LvA += 0x1e;
			ExpGain = LvA ? (int32)((uint32)LvD * (uint32)M[9] / (uint32)LvA) : 0;
			if (HP != 0 && HPMax) ExpGain = ExpGain * Dmg / HPMax;
		}
		Out.Dmg = Dmg;
	}

	int32 FGame::CanCounter(int32 A, int32 D)
	{
		const FUnit& P = U[A];
		const FUnit& Q = U[D];
		if (Q.Status[4] != 0) return -1;
		if (FMath::Abs((int32)P.X - Q.X) + FMath::Abs((int32)P.Y - Q.Y) != 1) return -1;
		const int32 Wp = FindEquipped(D, 0);
		if (Wp == -1) return -1;
		const uint8* It = Data.Item(SlotItem(D, Wp));
		return (It && It[0xb] == 1) ? 1 : -1;
	}

	int32 FGame::CanCounterAI(int32 D, int32 X, int32 Y)
	{
		const FUnit& Q = U[D];
		if (Q.Status[4] != 0) return -1;
		if (FMath::Abs(X - (int32)Q.X) + FMath::Abs(Y - (int32)Q.Y) != 1) return -1;
		const int32 Wp = FindEquipped(D, 0);
		if (Wp != -1)
		{
			const uint8* It = Data.Item(SlotItem(D, Wp));
			if (It && It[0xb] > 1) return -1;
			return 1;
		}
		return Wp;
	}

	int32 FGame::QuickStrikes(int32 A, int32 D, FMapHpFrame& Bar)
	{
		int32 Strikes = 1;
		const int32 Wp = FindEquipped(A, 0);
		const uint8* It = Data.Item(Wp >= 0 ? SlotItem(A, Wp) : 0);
		if (It[9] == 3) Strikes = 2;
		if (Rand() % 100 < 3) Strikes = 2;
		const FUnit& Q = U[D];
		for (; Strikes > 0 && Q.HP != 0; --Strikes)
		{
			const int32 Before = Q.HP;
			bool bMiss = false;
			const int32 HP = AttackOnce(A, D, bMiss);
			FxBlow(It, D, bMiss);
			for (int32 W = Before * 70 / Q.HPMax; W > HP * 69 / Q.HPMax; --W)
			{
				Bar.Width = W;
				FxShow(0.008);
			}
		}
		return Q.HP;
	}

	void FGame::Battle(int32 A, int32 D)
	{
		if (QuickBattle == 0) { AnimatedBattle(A, D); return; }
		CursorMode = 0;
		Redraw(0);
		CursorMode = 1;
		FMapFxUI& Fx = UI.MapFx;
		Fx.Layers = 1;
		const bool bCounter = CanCounter(A, D) == 1;
		if (bCounter) FaceTowards(D, A);
		FxHpFrame(D, Fx.Hp[0]);
		if (bCounter) FxHpFrame(A, Fx.Hp[1]);
		U[D].Dir = Dir_Down;   // the original turns everybody to the front here, but only the struck one is drawn again before the counterattack
		for (Fx.HpPicture = 0x27; Fx.HpPicture < 0x30; ++Fx.HpPicture) FxShow(0.025);
		FxShow(0.025);
		for (FMapHpFrame& H : Fx.Hp) H.Width = H.Unit < 0 ? 0 : U[H.Unit].HP * 69 / U[H.Unit].HPMax + 1;
		FxShow(0.02);
		if (QuickStrikes(A, D, Fx.Hp[0]) != 0 && CanCounter(A, D) == 1)
		{
			FaceTowards(A, D);
			FaceTowards(D, A);
			Fx.Paint = -1;
			GroundStep();
			QuickStrikes(D, A, Fx.Hp[1]);
		}
		Fx.Paint = -2;   // the frames stay until the map is drawn again
	}

	bool FGame::AnimInfo(int32 Entry, FAnimInfo& Out, bool bFx) const
	{
		// FIGANI / FDOTHER animation: u8 count, charge, start, ?; u32 frame offsets at +8;
		// frame = u16 x,y, u8 hit,sfx,dur,flag,? + image
		Out = FAnimInfo();
		const TArray<uint8> D = bFx ? Data.Other.Entry(Entry) : Data.Figani.Entry(Entry);
		if (D.Num() < 12 || D[0] == 0 || D.Num() < 8 + 4 * D[0]) return false;
		Out.Count = D[0];
		Out.Charge = D[1];
		Out.Start = D[2];
		Out.SfxBank = D[4] >= 1 && D[4] <= 6 ? Data.Exe.U8(0x4426e3 + D[4] - 1) : -1;
		for (int32 I = 0; I < Out.Count; ++I)
		{
			const int32 P = 8 + I * 4;
			const int32 O = D[P] | (D[P + 1] << 8) | (D[P + 2] << 16) | (D[P + 3] << 24);
			const bool bOk = O >= 0 && O + 8 < D.Num();
			Out.Hit.Add(bOk ? D[O + 4] : 0);
			Out.Sfx.Add(bOk ? D[O + 5] : 0);
			Out.Dur.Add(bOk ? D[O + 6] : 1);
			Out.Flag.Add(bOk ? D[O + 7] : 0);
		}
		return true;
	}

	int32 FGame::BattleBgOf(int32 I, bool bPlatform)
	{
		if (TestBg) return TestBg;
		const FUnit& W = U[I];
		const bool bFlies = (W.Class == 0x13 || W.Race == 4 || W.Race == 5) && W.Type != 0x1c;
		const int32 Sky = Data.Exe.U8(0x442470 + Stage);
		const int32 Terrain = CellInfo(W.X, W.Y).Attr2;
		if (!bFlies) return Terrain;
		if (bPlatform) return Sky;
		return Sky != 0 ? Sky : Terrain;
	}

	int32 FGame::TargetsBg(int32 N, const uint8* T)
	{
		// ground of the targets, the sky if all of them fly
		int32 Bg = Data.Exe.U8(0x442470 + Stage);
		for (int32 K = N - 1; K >= 0; --K) if (!IsFlying(T[K]) || Bg == 0) Bg = CellInfo(U[T[K]].X, U[T[K]].Y).Attr2;
		return Bg;
	}

	void FGame::ScenePanel(int32 I)
	{
		if (DuelBg) return;
		if (U[I].Side == Side_Enemy || (Stage == 0x18 && I == 0x11)) UI.Battle.PanelLow = I;
		else UI.Battle.PanelHigh = I;
	}

	void FGame::SceneChangeSides(int32 Shown, int32 ShownFig, int32 NewBg, int32 NewPlatform, bool bLeftward)
	{
		FBattleUI& B = UI.Battle;
		const int32 Dir = bLeftward ? -1 : 1;
		for (int32 I = 1; I < 10; ++I)
		{
			B.SceneDX = Dir * I * 32;
			B.Streak = I % 3;
			B.StreakDX = B.SceneDX - Dir * 320;
			Touch();
			WaitSkippable(DrawTime);
		}
		B.Bg = NewBg;
		B.Platform = NewPlatform;
		B.PlatformDX = 0;
		B.PanelLow = B.PanelHigh = -1;
		ScenePanel(Shown);
		B.NumFigs = 1;
		B.Figs[0] = FBattleFig();
		B.Figs[0].Entry = ShownFig;
		for (int32 I = 1; I < 11; ++I)
		{
			B.StreakDX = Dir * I * 32;
			B.Streak = (I + 1) % 3;
			B.SceneDX = B.StreakDX - Dir * 320;
			Touch();
			WaitSkippable(DrawTime);
		}
		B.Streak = -1;
		B.SceneDX = 0;
		Touch();
	}

	int32 FGame::AnimatedStrikes(int32 A, int32 D)
	{
		FBattleUI& B = UI.Battle;
		const int32 AtkFig = U[A].Type * 3 + 1, DefFig = U[D].Type * 3;
		FAnimInfo An, Df;
		AnimInfo(AtkFig, An);
		AnimInfo(DefFig, Df);
		const bool bCharge = An.Charge != 0;
		const bool bAtkEnemy = U[A].Side == Side_Enemy;
		const int32 Platform = BattleBgOf(bAtkEnemy ? D : A, true);
		int32 HitFrames = 0;
		for (const uint8 H : An.Hit) HitFrames += H ? 1 : 0;
		HitFrames = FMath::Max(1, HitFrames);
		int32 Strikes = Rand() % 100 < 3 ? 2 : 1;
		bool bDoubleUsed = false;
		int32 HP = U[D].HP;
		int32 Shake = 0, DefFrame = 0, DefTick = 0;
		// test switch -FD2BattleShot: a screenshot of every tick, best with a small -FD2Speed
		const bool bShots = FParse::Param(FCommandLine::Get(), TEXT("FD2BattleShot"));
		auto Shot = [&](int32 F, int32 T) { if (bShots) Host.Screenshot(FString::Printf(TEXT("battle_%03d_%03d_%d_%02d_%d"), AtkFig / 3, DefFig / 3, B.Strike, F, T)); };
		while (Strikes != 0)
		{
			--Strikes;
			const int32 Before = U[D].HP;
			FHit H;
			if (DuelBg) H.Miss = 0;
			else AttackCalc(A, D, H);
			if (!bDoubleUsed && H.Double != 0) { bDoubleUsed = true; ++Strikes; }
			B.Attacker = A;
			B.Defender = D;
			++B.Strike;
			int32 F = 0, HitN = 0;
			if (bCharge)
			{
				// run-up on the attacker's own side, then the view crosses over
				for (; F < An.Start && F < An.Count; ++F)
				{
					if (An.Sfx[F]) Sfx(An.SfxBank, An.Sfx[F]);
					B.NumFigs = 1;
					B.Figs[0] = FBattleFig();
					B.Figs[0].Entry = AtkFig;
					B.Figs[0].Frame = F;
					Touch();
					Shot(F, 0);
					WaitTick(FMath::Max<int32>(1, An.Dur[F]));
				}
				SceneChangeSides(D, DefFig, BattleBgOf(D, false), bAtkEnemy ? Platform : -1, bAtkEnemy);
			}
			bool bSolid = false;
			for (; F < An.Count; ++F)
			{
				if (An.Hit[F] == 0)
				{
					if (An.Sfx[F]) Sfx(An.SfxBank, An.Sfx[F]);
				}
				else
				{
					++HitN;
					HP = FMath::Max(0, Before - HitN * H.Dmg / HitFrames);
					U[D].HP = (uint16)HP;
					if (!H.Miss)
					{
						Shake = 5;
						bSolid = true;
						if (An.Sfx[F]) Sfx(An.SfxBank, An.Sfx[F]);
					}
					else if (An.Sfx[F])
					{
						Sfx(An.SfxBank, 0);
					}
				}
				for (int32 T = 0; T < An.Dur[F]; ++T)
				{
					const int32 SX = Data.Exe.S32(0x44266c + Shake * 4);
					const int32 SY = bCharge ? 0 : Data.Exe.S32(0x442684 + Shake * 4);
					FBattleFig Atk, Def;
					Atk.Entry = AtkFig;
					Atk.Frame = F;
					Def.Entry = DefFig;
					Def.Frame = DefFrame;
					Def.bSolid = bSolid;
					Def.DX = bAtkEnemy ? SX : -SX;
					Def.DY = bAtkEnemy ? SY : -SY;
					// frame flag bit 0 swaps which of the two is drawn in front
					const bool bAtkOnTop = bAtkEnemy ? (An.Flag[F] & 1) != 0 : (An.Flag[F] & 1) == 0;
					B.NumFigs = 2;
					B.Figs[0] = bAtkOnTop ? Def : Atk;
					B.Figs[1] = bAtkOnTop ? Atk : Def;
					Touch();
					Shot(F, T);
					if (An.Hit[F] == 1 && HitN == HitFrames)
					{
						// palette colour 0 flashes: green for a poisoning blow, white for a critical
						if (H.Poison) { B.Back = FLinearColor::FromSRGBColor(FColor(4, 129, 0)); Touch(); Delay(20); B.Back = FLinearColor::Black; Touch(); }
						if (H.Crit) { B.Back = FLinearColor::White; Touch(); Delay(20); B.Back = FLinearColor::Black; Touch(); Delay(40); }
					}
					if (++DefTick >= FMath::Max<int32>(1, Df.Dur.IsValidIndex(DefFrame) ? Df.Dur[DefFrame] : 1))
					{
						DefTick = 0;
						DefFrame = Df.Count ? (DefFrame + 1) % Df.Count : 0;
					}
					if (Shake) --Shake;
					bSolid = false;
					WaitTick(1);
				}
				if (DuelBg == 1 && HitN == HitFrames) return HP;     // the names of the staff come after the last blow
			}
			if (HitN == 0)
			{
				// an animation without hit frames still deals its damage
				HP = FMath::Max(0, Before - H.Dmg);
				U[D].HP = (uint16)HP;
				Touch();
			}
			if (HP == 0) Strikes = 0;
			if (Strikes != 0 && An.Charge == 1)
			{
				// back to the attacker's side for the next blow
				SceneChangeSides(A, AtkFig, BattleBgOf(A, false), bAtkEnemy ? -1 : Platform, !bAtkEnemy);
			}
		}
		return HP;
	}

	void FGame::AnimatedBattle(int32 A, int32 D)
	{
		const bool bAtkEnemy = U[A].Side == Side_Enemy;
		const int32 EnemyI = bAtkEnemy ? A : D, PlayerI = bAtkEnemy ? D : A;
		const int32 AtkIdle = U[A].Type * 3, DefIdle = U[D].Type * 3;
		FAnimInfo An;
		AnimInfo(U[A].Type * 3 + 1, An);
		const bool bCharge = An.Charge != 0;
		const int32 Platform = BattleBgOf(PlayerI, true);
		FBattleUI& B = UI.Battle;
		SceneOpen(A, D, BattleBgOf(bCharge ? A : EnemyI, false));
		if (!bCharge) ScenePanel(D);
		SceneIntro(A, AtkIdle, DefIdle, bCharge, Platform);
		const int32 Left = AnimatedStrikes(A, D);
		if (Left != 0 && CanCounter(A, D) == 1) AnimatedStrikes(D, A);
		if (!bCharge)
		{
			B.NumFigs = 2;
			B.Figs[0] = FBattleFig();
			B.Figs[0].Entry = DefIdle;
			B.Figs[1] = FBattleFig();
			B.Figs[1].Entry = AtkIdle;
			Touch();
		}
		WaitTick(6);
		SceneClose();
	}

	void FGame::SceneOpen(int32 A, int32 D, int32 Bg)
	{
		FadeOut();
		UI.Battle = FBattleUI();
		UI.Battle.bScene = true;
		UI.Battle.Attacker = A;
		UI.Battle.Defender = D;
		UI.Battle.Bg = Bg;
		UI.Main = EPanel::Battle;
		ScenePanel(A);
	}

	void FGame::SceneClose()
	{
		FadeOut();
		UI.Battle = FBattleUI();
		UI.Main = EPanel::None;
		Redraw(1);
		FadeIn();
	}

	void FGame::SceneIntro(int32 A, int32 AtkFig, int32 DefFig, bool bAlone, int32 Platform)
	{
		FBattleUI& B = UI.Battle;
		const bool bAtkEnemy = U[A].Side == Side_Enemy;
		for (int32 I = 8; I >= 0; --I)
		{
			FBattleFig Atk, Def;
			Atk.Entry = AtkFig;
			Atk.DX = bAtkEnemy ? -I * 10 : I * 10;
			Def.Entry = DefFig;
			B.NumFigs = 0;
			if (!bAtkEnemy)
			{
				if (!bAlone) B.Figs[B.NumFigs++] = Def;
				B.Platform = Platform;
				B.PlatformDX = I * 10;
				B.Figs[B.NumFigs++] = Atk;
			}
			else
			{
				B.Platform = bAlone ? -1 : Platform;
				B.PlatformDX = 0;
				B.Figs[B.NumFigs++] = Atk;
				if (!bAlone) B.Figs[B.NumFigs++] = Def;
			}
			Shade(I * 6 / 63.f);
			Touch();
			WaitSkippable(DrawTime);
		}
		Shade(0.f);
		B.PlatformDX = 0;
	}

	void FGame::SceneSpell(int32 C, int32 S, int32 N, const uint8* T, bool bSpend)
	{
		if (N <= 0 || S < 0 || S > 9)
		{
			if (bSpend) SpendMP(C, S);
			return;
		}
		FBattleUI& B = UI.Battle;
		const bool bCasterEnemy = U[C].Side == Side_Enemy;
		const int32 Fx = Data.Exe.U8((bCasterEnemy ? 0x4426cf : 0x4426c6) + S);
		const int32 SfxBank = Data.Exe.U8(0x4426d9 + S);
		int32 CastFig = U[C].Type * 3 + 2;
		FAnimInfo Cast, Eff, TgInfo;
		if (!AnimInfo(CastFig, Cast) || Cast.Count == 0)
		{
			CastFig = U[C].Type * 3 + 1;
			AnimInfo(CastFig, Cast);
		}
		AnimInfo(Fx, Eff, true);
		const int32 First = T[0];
		const int32 CasterBg = BattleBgOf(C, false), TargetBg = TargetsBg(N, T);
		SceneOpen(C, First, bCasterEnemy ? CasterBg : TargetBg);
		ScenePanel(First);
		SceneIntro(C, U[C].Type * 3, U[First].Type * 3, false, bCasterEnemy ? TargetBg : CasterBg);

		// ---- test switches: -FD2SpellTrace writes what every tick shows to Saved/FD2Auto/spell_*_trace.txt, -FD2SpellShot=N
		// takes a screenshot every N ticks, -FD2FixedRand, -FD2ForceHit and -FD2ForceMiss make runs repeatable
		const bool bTrace = FParse::Param(FCommandLine::Get(), TEXT("FD2SpellTrace"));
		const bool bForceHit = FParse::Param(FCommandLine::Get(), TEXT("FD2ForceHit"));
		const bool bForceMiss = FParse::Param(FCommandLine::Get(), TEXT("FD2ForceMiss"));
		int32 ShotStep = 0;
		FParse::Value(FCommandLine::Get(), TEXT("FD2SpellShot="), ShotStep);
		const FString RunName = FString::Printf(TEXT("spell_%d_%s%s"), S, bCasterEnemy ? TEXT("enemy") : TEXT("player"), N > 1 ? TEXT("_multi") : TEXT(""));
		TArray<FString> Trace;
		FString SfxLog;

		FSpellBlitState Fxs;
		Fxs.Game = this;
		Fxs.FxDur = Eff.Dur;
		Fxs.bFixedSeed = FParse::Param(FCommandLine::Get(), TEXT("FD2FixedRand"));
		auto Sound = [&](int32 Id, int32 Channel)
		{
			if (SfxOn) Host.OnSfx(SfxBank, Id, Channel);
			if (bTrace) SfxLog += FString::Printf(TEXT(" %d%s"), Id, Channel ? TEXT("B") : TEXT("A"));
		};
		auto Blit = [&](int32 Mode) { return SpellBlitTable[S](Data, Fxs, C, bCasterEnemy, Fx, B, Mode, Sound); };

		FBattleFig Cf, Tf;            // caster and target as they are drawn
		int32 TgTick = 0;
		auto SetTarget = [&](int32 I)
		{
			Tf = FBattleFig();
			Tf.Entry = U[I].Type * 3;
			TgTick = 0;
			AnimInfo(Tf.Entry, TgInfo);
		};
		auto StepTarget = [&]()
		{
			if (++TgTick < (TgInfo.Dur.IsValidIndex(Tf.Frame) ? TgInfo.Dur[Tf.Frame] : 1)) return;
			TgTick = 0;
			Tf.Frame = TgInfo.Count > 0 ? (Tf.Frame + 1) % TgInfo.Count : 0;
		};
		auto Present = [&](const TCHAR* Phase, bool bCasterOnTop = false)
		{
			B.NumFigs = 2;
			B.Figs[bCasterOnTop ? 1 : 0] = Cf;
			B.Figs[bCasterOnTop ? 0 : 1] = Tf;
			Touch();
			if (ShotStep > 0 && Trace.Num() % ShotStep == 0) Host.Screenshot(FString::Printf(TEXT("%s_%03d"), *RunName, Trace.Num()));
			if (!bTrace && ShotStep <= 0) return;
			FString Line = Phase;
			for (int32 Side = 0; Side < 2; ++Side)
			{
				Line += Side ? TEXT(" | over") : TEXT(" | under");
				for (int32 I = 0; I < B.NumFx; ++I)
				{
					if (B.Fx[I].bUnder == (Side == 0)) Line += FString::Printf(TEXT(" %d@%d,%d"), B.Fx[I].Frame, B.Fx[I].X, B.Fx[I].Y);
				}
			}
			Line += FString::Printf(TEXT(" | caster %d:%d@%d | target %d:%d@%d,%d flash %x | bg %d lut %d | hp %d | sfx%s"), Cf.Entry, Cf.Frame, Cf.DX,
				Tf.Entry, Tf.Frame, Tf.DX, Tf.DY, Tf.Flash, B.SceneDY, B.BgLut, U[B.Defender].HP, *SfxLog);
			for (const int32 I : { C, B.Defender }) Line += FString::Printf(TEXT(" | panel %d %d %d %d %d"), U[I].Level, U[I].HP, U[I].HPMax, U[I].MP, U[I].MPMax);
			Trace.Add(Line);
			SfxLog.Reset();
		};

		const int32 Lut = S == 8 ? 0x13 : (S > 3 ? 0x0f : 0x0b);
		const FLinearColor Glow = SpellGlow(S);
		int32 Flashes = 0;
		Cf.Entry = CastFig;
		SetTarget(First);
		for (Cf.Frame = 0; Cf.Frame < FMath::Min(Cast.Start, Cast.Count); ++Cf.Frame)
		{
			if (Cast.Hit[Cf.Frame] == 1)
			{
				if (bSpend) SpendMP(C, S);
				B.BgLut = Lut;
				Flashes = 6;
				Sound(0, 0);
			}
			for (int32 Tk = 0; Tk < Cast.Dur[Cf.Frame]; ++Tk)
			{
				Present(TEXT("cast"), bCasterEnemy);
				if (Flashes > 0)
				{
					--Flashes;
					B.Back = Glow;
					Delay(30);
					B.Back = FLinearColor::Black;
				}
				WaitTick(1);
				StepTarget();
			}
		}

		// ---- the death spell (咒殺) sends its caster off the screen first (no tick wait in the original: one step per screen refresh)
		auto SlideCaster = [&](int32 Step)
		{
			Cf.Entry = Step < 10 ? U[C].Type * 3 : -1;
			Cf.Frame = 0;
			Cf.DX = Step * -10;
			SetTarget(First);
			Present(TEXT("slide"));
			Delay(14);
		};
		if (S == 9)
		{
			for (int32 Step = 0; Step <= 10; ++Step) SlideCaster(Step);
			Delay(500);
		}
		else
		{
			Cf.Frame = FMath::Max(0, Cast.Count - 1);
		}

		// ---- gathering
		int32 Ticks = Blit(0);
		SetTarget(First);
		for (int32 Tk = 0; Tk < Ticks; ++Tk)
		{
			B.NumFx = 0;
			Blit(1);
			Blit(2);
			Present(TEXT("gather"));
			WaitTick(1);
			StepTarget();
		}

		const int32 MaxHits = Data.Exe.U8(0x4426bc + S);
		int32 Flash = 8, Knock = 3, KnockSide = -1;
		for (int32 K = 0; K < N; ++K)
		{
			const int32 Tg = T[K];
			Ticks = Blit(3);
			SetTarget(Tg);
			const int32 Before = U[Tg].HP;
			int32 Dmg = bForceMiss ? 0 : MagicDamage(Tg, S);
			if (bForceHit && Dmg == 0)
			{
				const uint8* Sp = Data.Spell(S);
				Dmg = ApplyDamage(Tg, (int16)(Sp[0] | (Sp[1] << 8)) * Data.Exe.S32(0x441f96 + (U[Tg].Class - 1) * 4) / 10);
			}
			const int32 After = U[Tg].HP;
			U[Tg].HP = (uint16)Before;
			int32 Hits = 0;
			for (int32 Tk = 0; Tk < Ticks; ++Tk)
			{
				B.SceneDY = (S == 3 || S == 7 || S == 9) && Tk % 2 == 0 ? -1 : 0;
				B.NumFx = 0;
				Blit(4);
				if (Dmg != 0)
				{
					Tf.DX = Data.Exe.S32(0x44269c + Knock * 4) * KnockSide;
					Tf.DY = Data.Exe.S32(0x4426ac + Knock * 4);
					Tf.Flash = (Flash << 8) | (S > 3 ? 0xb0 : 0x20);
					Flash = Flash == 2 ? 8 : Flash - 1;
					Knock = FMath::Min(Knock + 1, 3);
				}
				const bool bHit = Blit(5) == 1;
				Present(TEXT("target"));
				WaitTick(1);
				StepTarget();
				if (bHit && Dmg != 0)
				{
					if (Hits < MaxHits) U[Tg].HP = (uint16)(Before - (Before - After) * ++Hits / MaxHits);
					Knock = 0;
					KnockSide = 1 - Fxs.Rand() % 3;
				}
			}
			U[Tg].HP = (uint16)After;
			B.SceneDY = 0;
			if (K == N - 1) break;

			const int32 Out = bCasterEnemy ? 35 : -35;
			for (int32 Tk = 0; Tk < 9; ++Tk)
			{
				Tf = FBattleFig();
				Tf.Entry = U[T[Tk < 4 ? K : K + 1]].Type * 3;
				Tf.DX = Out * (Tk < 4 ? Tk + 1 : 8 - Tk);
				B.SceneDY = (S == 3 || S == 7) && Tk % 2 == 0 ? -1 : 0;
				B.NumFx = 0;
				Blit(4);
				Blit(5);
				Present(TEXT("next"));
				WaitTick(1);
			}
			B.SceneDY = 0;
			B.Defender = T[K + 1];
			B.PanelLow = B.PanelHigh = -1;
			ScenePanel(C);
			ScenePanel(B.Defender);
		}

		// ---- fading
		Ticks = Blit(6);
		Tf.DX = Tf.DY = Tf.Flash = 0;
		for (int32 Tk = 0; Tk < Ticks; ++Tk)
		{
			B.NumFx = 0;
			Blit(7);
			Blit(8);
			Present(TEXT("fade"));
			WaitTick(1);
			StepTarget();
		}
		B.NumFx = 0;
		if (S == 9)
		{
			for (int32 Step = 7; Step >= 0; --Step) SlideCaster(Step);
			Cf.Entry = CastFig;
		}

		// ---- the backdrop goes back towards its own colours in three steps. The original recolours it after it was copied, so
		// every picture still shows the step before and the last one (eight ticks) stays on the third step
		Cf.Frame = 0;
		for (int32 I = 1; I <= 4; ++I)
		{
			if (I > 1) B.BgLut = Lut + I - 1;   // some casters have no release frame, so nothing was recoloured yet
			Present(TEXT("end"));
			WaitTick(I < 4 ? 1 : 8);
			StepTarget();
		}
		if (bTrace) FFileHelper::SaveStringArrayToFile(Trace, *(FPaths::ProjectSavedDir() / TEXT("FD2Auto") / RunName + TEXT("_trace.txt")));
		SceneClose();
	}

	void FGame::SceneCast(int32 C, int32 S, int32 Fig, const FAnimInfo& An, int32 Target)
	{
		// frames 0 .. header byte 2 of a special technique or of great magic (0x20..), with the idle target if it stands there. The MP
		// is paid on the release frame; for great magic the backdrop changes its colours then and palette colour 0 flashes six times
		FBattleUI& B = UI.Battle;
		const bool bGreat = S >= 0x20, bEnemy = U[C].Side == Side_Enemy;
		FAnimInfo Df;
		if (Target >= 0) AnimInfo(U[Target].Type * 3, Df);
		int32 Flashes = 0, DefTick = 0;
		FBattleFig Cf, Tf;
		Cf.Entry = Fig;
		if (Target >= 0) Tf.Entry = U[Target].Type * 3;
		for (Cf.Frame = 0; Cf.Frame < FMath::Min(An.Start, An.Count); ++Cf.Frame)
		{
			if (!bGreat && An.Sfx[Cf.Frame]) Sfx(An.SfxBank, An.Sfx[Cf.Frame]);
			if (An.Hit[Cf.Frame] == 1)
			{
				SpendMP(C, S);
				if (bGreat)
				{
					B.BgLut = S < 0x22 ? 0x13 : 0x0f;
					Flashes = 6;
					Sfx(Data.Exe.U8(0x442668 + S - 0x20), 0);
				}
			}
			for (int32 Tk = 0; Tk < An.Dur[Cf.Frame]; ++Tk)
			{
				B.NumFigs = 2;
				B.Figs[bEnemy ? 1 : 0] = Cf;
				B.Figs[bEnemy ? 0 : 1] = Tf;
				if (Flashes > 0)
				{
					--Flashes;
					B.Back = SpellGlow(S);
					Delay(30);
					B.Back = FLinearColor::Black;
				}
				FxShow(ToTick(1));
				if (Df.Count > 0 && ++DefTick >= Df.Dur[Tf.Frame]) { DefTick = 0; Tf.Frame = (Tf.Frame + 1) % Df.Count; }
			}
		}
	}

	void FGame::SceneAttackAlone(int32 I, int32 FirstFrame)
	{
		FAnimInfo An;
		AnimInfo(U[I].Type * 3 + 1, An);
		SceneOpen(I, I, CellInfo(U[I].X, U[I].Y).Attr2);
		SceneIntro(I, U[I].Type * 3, -1, true, 3);
		FBattleFig& Fig = UI.Battle.Figs[0];
		Fig.Entry = U[I].Type * 3 + 1;
		for (Fig.Frame = FirstFrame; Fig.Frame < An.Count; ++Fig.Frame)
		{
			if (An.Sfx[Fig.Frame]) Sfx(An.SfxBank, An.Sfx[Fig.Frame]);
			FxShow(ToTick(An.Dur[Fig.Frame]));
		}
		Fig.Frame = FMath::Max(0, An.Count - 1);
		WaitTick(6);
		SceneClose();
	}

	void FGame::ScriptedDuel(int32 A, int32 D)
	{
		bSkipTalk = false;   // skipping the talk before it does not skip the fight
		AnimatedBattle(A, D);
	}

	void FGame::DeathCheck()
	{
		TArray<uint8> Seen;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if ((W.Flags & 1) == 0 && W.HP == 0 && W.X >= ScrollX - 1 && W.X <= ScrollX + ViewW && W.Y >= ScrollY - 1 && W.Y <= ScrollY + ViewH + 1) Seen.Add((uint8)I);
		}
		if (Seen.Num())
		{
			FMapFxUI& Fx = UI.MapFx;
			Fx.Layers = 1;
			for (int32 F = 0; F < 13; ++F)
			{
				for (int32 I = 0; I < NU; ++I) if ((U[I].Flags & 1) == 0 && U[I].HP == 0) U[I].Dir = (uint8)(F % 4);
				GroundStep();
				FxShow(ToTick(1));
			}
			// the ground takes its next step now, but it shows only behind the second half of the explosion
			int32 Was[4] = { Toggle, Wave, BackAt, Shiver };
			auto Exchange = [&]() { Swap(Was[0], Toggle); Swap(Was[1], Wave); Swap(Was[2], BackAt); Swap(Was[3], Shiver); };
			GroundStep();
			Exchange();
			Sfx(0, 3);
			Fx.Targets = Seen;
			Fx.Bank = 5;
			Fx.Lift = 30;
			for (Fx.Under = 0; Fx.Under < 6; ++Fx.Under)
			{
				Fx.Picture = 0x44 + Fx.Under;
				FxShow(ToTick(1));
			}
			Exchange();
			Fx.Under = 0;
		}
		for (int32 I = 0; I < NU; ++I) if (U[I].HP == 0) U[I].Flags = 1;
		if (Seen.Num() == 0) return;
		for (UI.MapFx.Picture = 0x4a; UI.MapFx.Picture < 0x50; ++UI.MapFx.Picture) FxShow(ToTick(1));
		UI.MapFx = FMapFxUI();
		Redraw(0);
	}

	int32 FGame::GrowthRoll(int16* Stat, const uint8* G, int32 Msg, int32 Line)
	{
		const int32 Lo = G[0];
		const int32 Span = (int32)G[1] - Lo;
		int32 R = 0;
		if (Span != 0) R = Rand() % Span;
		TextNum = Lo + R;
		if (TextNum != 0)
		{
			if (Line == 3) { ScrollText(); Line = 2; }
			FlushKeys();
			PortraitText(Msg, Line);
			*Stat = (int16)(*Stat + TextNum);
			++Line;
		}
		return Line;
	}

	void FGame::GainExp(int32 I)
	{
		FUnit& W = U[I];
		const uint8 T = W.Type;
		if (ExpGain == 0 || (W.Flags & 1) != 0) return;
		const bool bSpecial = (T == 0x1e || T == 0x1f);
		if (W.Level == (bSpecial ? 99 : 40)) return;
		const uint8* G = Data.Growth(W.Type);
		int32 Total = ExpGain + W.Exp;
		TextNum = ExpGain;
		FlushKeys();
		PortraitOpen(W.Type);
		PortraitText(0x1e8, 0);
		Face(0);
		int32 Line = 2;
		while (Total > 99)
		{
			FlushKeys();
			++W.Level;
			PortraitText(0x1e9, 1);
			Line = GrowthRoll(&W.APBase, G, 0x1ea, Line);
			Line = GrowthRoll(&W.DPBase, G + 2, 0x1eb, Line);
			Line = GrowthRoll(&W.DXBase, G + 4, 0x1ec, Line);
			Line = GrowthRoll(reinterpret_cast<int16*>(&W.HPMax), G + 6, 0x1ed, Line);
			Line = GrowthRoll(reinterpret_cast<int16*>(&W.MPMax), G + 8, 0x1ee, Line);
			if (G[10] != 0xff)
			{
				const uint8* L = Data.SpellLearn(G[10]);
				for (int32 K = 0; K < 6 && L; ++K)
				{
					if (W.Level == L[K * 2])
					{
						TextArg1 = L[K * 2 + 1] + 0x1b9;
						LearnSpell(I, L[K * 2 + 1]);
						PortraitText(0x24b, Line);
					}
				}
			}
			RecalcStats(I);
			Total -= 100;
			if ((bSpecial && W.Level == 99) || W.Level == 0x1e) Total = 0;
		}
		WaitTickOrKey(11);
		PortraitClose();
		W.Exp = (uint8)Total;
		ExpGain = 0;
	}

	// ------------------------------------------------------------------ drops / chests
	int32 FGame::CollectDrops(uint8* Out, int32 OnlyText)
	{
		int32 N = 0;
		for (int32 I = 0; I < NU; ++I)
		{
			const FUnit& W = U[I];
			if ((W.Flags & 1) != 0 || W.HP != 0) continue;
			if (OnlyText ? W.DropType == 3 : W.DropType != 0xff)
			{
				FMemory::Memcpy(Out + N * 3, &W.Raw()[0x31], 3);
				++N;
			}
		}
		return N;
	}

	void FGame::GiveDrops(int32 I, int32 N, const uint8* List)
	{
		for (int32 K = 0; K < N; ++K)
		{
			FlushKeys();
			const uint8 Type = List[K * 3];
			const uint16 Val = (uint16)(List[K * 3 + 1] | (List[K * 3 + 2] << 8));
			FUnit& W = U[I];
			if (Type == 0)
			{
				if (W.Side != 2) return;
				TextArg1 = Val + 0xb5;
				PortraitOpen(W.Type);
				PortraitText(0x1b0, 0);
				Face(0);
				if (AddItem(I, Val) == -1)
				{
					WaitTalk(false);
					PortraitClose();
					Delay(100);
					PortraitOpen(W.Type);
					PortraitText(0x1b1, 0);
					Face(0);
					const int32 Y = YesNo();
					YesNoClose();
					int32 Line = 1;
					if (Y == 1 && MenuSel == 0)
					{
						PortraitClose();
						if (PickItem(I, false))
						{
							RemoveItem(I, MenuSel);
							AddItem(I, Val);
							continue;
						}
						Delay(100);
						PortraitOpen(W.Type);
						Line = 0;
					}
					PortraitText(0x1b2, Line);
					Delay(200);
				}
				else
				{
					WaitTalk(false);
				}
				PortraitClose();
			}
			else if (Type == 1)
			{
				if (W.Side != 2) return;
				PortraitOpen(W.Type);
				TextNum = Val;
				PortraitText(0x1b3, 0);
				Face(0);
				WaitTalk(false);
				PortraitClose();
				Gold += TextNum;
			}
			else if (Type == 2)
			{
				Delay(200);
				RunEvent(Val, I);
			}
			else if (Type == 3)
			{
				TGuardValue<bool> Talk(bSkipTalk, bSkipTalk);   // Esc in someone's last words skips no more than these
				Say(Val);
			}
		}
	}

	void FGame::ChestOrSearch(int32 I)
	{
		const FCell C = CellInfo(CurX, CurY);
		const int32 Idx = C.Index;
		const uint8 Attr = C.Attr0;
		if ((Attr & 0x60) == 0) return;
		if (Flags32[Idx] != 0) return;
		FUnit& W = U[I];
		FlushKeys();
		PortraitOpen(W.Type);
		const bool bChest = (Attr & 0x20) != 0;
		PortraitText(bChest ? 0x1a5 : 0x1ac, 0);
		Face(0);
		const int32 Y = YesNo();
		YesNoClose();
		if (!(Y == 1 && MenuSel == 0))
		{
			Delay(100);
			PortraitText(0x19c, 1);
			Delay(200);
			PortraitClose();
			return;
		}
		Sfx(1, 0xc);
		Delay(300);
		uint8* Entry = &State[0x53 + Idx * 3];
		const uint16 Val = (uint16)(Entry[1] | (Entry[2] << 8));
		const uint8 Type = Entry[0];
		if (Type == 0)
		{
			TextArg1 = Val + 0xb5;
			PortraitText(bChest ? 0x1a6 : 0x1ad, 1);
			Face(0);
			if (AddItem(I, Val) == -1)
			{
				WaitTalk(false);
				PortraitClose();
				Delay(100);
				PortraitOpen(W.Type);
				PortraitText(0x1a7, 0);
				Face(0);
				const int32 Y2 = YesNo();
				YesNoClose();
				int32 Line = 1;
				if (Y2 == 1 && MenuSel == 0)
				{
					PortraitClose();
					if (PickItem(I, false))
					{
						const uint8 Old = SlotItem(I, MenuSel);
						RemoveItem(I, MenuSel);
						AddItem(I, Val);
						Entry[1] = Old;
						Entry[2] = 0;
						Delay(100);
						PortraitOpen(W.Type);
						TextArg2 = Old + 0xb5;
						PortraitText(0x1a9, 0);
						Face(0);
						WaitTalk(false);
						PortraitClose();
						return;
					}
					Delay(100);
					PortraitOpen(W.Type);
					Line = 0;
				}
				PortraitText(0x1a8, Line);
				Delay(200);
				PortraitClose();
				return;
			}
			Flags32[Idx] = 1;
			WaitTalk(false);
			PortraitClose();
		}
		else if (Type != 1)
		{
			Delay(200);
			PortraitClose();
			RunEvent(Val, I);
			return;
		}
		else
		{
			int32 Msg;
			if (Val == 0) Msg = bChest ? 0x1ab : 0x1af;
			else { TextNum = Val; Msg = bChest ? 0x1aa : 0x1ae; }
			PortraitText(Msg, 1);
			Face(0);
			WaitTalk(false);
			PortraitClose();
			Gold += TextNum; // the original adds the last TextNum even for empty chests
			Flags32[Idx] = 1;
		}
		ApplyOpenedChests();
	}

	bool FGame::RestHealAI(int32 I)
	{
		FUnit& W = U[I];
		if (W.HP == W.HPMax || W.Status[3] != 0 || W.Status[4] != 0) return false;
		CursorMode = 0;
		CursorToUnit(I);
		WaitTick(1);
		FxRest({ (uint8)I }, ToTick(1));
		WaitTick(1);
		W.HP = (uint16)FMath::Min<int32>(W.HP + W.HPMax / 5, W.HPMax);
		CursorMode = 1;
		return true;
	}

	// ------------------------------------------------------------------ magic arithmetic
	int32 FGame::MagicDamage(int32 T, int32 Spell)
	{
		const FUnit& W = U[T];
		const uint8* S = Data.Spell(Spell);
		const int16 Power = (int16)(S[0] | (S[1] << 8));
		const int32 Mult = Data.Exe.S32(0x441f96 + (W.Class - 1) * 4);
		const int32 Chance = S[2];
		if ((Spell < 10 || Spell > 0xc || !IsFlying(T)) && Rand() % 100 < Chance)
		{
			return ApplyDamage(T, Power * Mult / 10);
		}
		return 0;
	}

	int32 FGame::ApplyDamage(int32 T, int32 Dmg)
	{
		FUnit& W = U[T];
		const int32 HPBefore = W.HP;
		const int32 HPMax = W.HPMax;
		const int32 Real = (Dmg * 9) / 10 + ((Rand() % 100) * Dmg) / 1000;
		int32 HP = HPBefore - (bDevGuard && W.Side == 2 ? 0 : bDevKill && W.Side == 0 ? HPBefore : Real);
		if (HP < 0) HP = 0;
		W.HP = (uint16)HP;
		if (W.Type > 0x43)
		{
			const uint8* M = Data.Monster(W.Type - 0x44);
			int32 E = (int32)M[9] * (int32)W.Level;
			if (HP != 0 && HPMax) E = (E * Real) / HPMax;
			ExpGain += E;
		}
		return Real;
	}

	int32 FGame::HealHP(int32 T, int32 Amt)
	{
		FUnit& W = U[T];
		const int32 Max = W.HPMax;
		const int32 A = (Amt * 9) / 10;
		const int32 B = ((Rand() % 100) * Amt) / 1000;
		int32 HP = W.HP + A + B;
		if (Max < HP) HP = Max;
		const int32 Before = W.HP;
		W.HP = (uint16)HP;
		int32 Lv = W.Level;
		if (W.Class > 8 && W.Class < 0x19) Lv += 0x1e;
		if (W.Type < 0x4b && Max) ExpGain += (Lv * 0x28 * (HP - Before)) / Max;
		return B + A;
	}

	int32 FGame::HealMP(int32 T, int32 Amt)
	{
		FUnit& W = U[T];
		const int32 Max = W.MPMax;
		const int32 A = (Amt * 9) / 10;
		const int32 B = ((Rand() % 100) * Amt) / 1000;
		int32 MP = W.MP + A + B;
		if (Max < MP) MP = Max;
		const int32 Before = W.MP;
		W.MP = (uint16)MP;
		if (W.Type < 0x4b && Max) ExpGain += ((MP - Before) * W.Level * 0x28) / Max;
		return B + A;
	}

	void FGame::SpendMP(int32 C, int32 Spell)
	{
		U[C].MP = (uint16)(U[C].MP - Data.Spell(Spell)[5]);
	}

	void FGame::SpellDamageAll(int32 C, int32 Spell, int32 N, const uint8* T, bool bSpend, bool bLightning)
	{
		const bool bQuake = Spell >= 10 && Spell <= 12;
		if (bQuake && Spell > 10)
		{
			Sfx(2, 2);
			FxCircle(C, Spell == 11 ? 0xf : 0x1e, Spell == 11 ? 10 : 0x10);
		}
		if (!bQuake)
		{
			FxEffect(Spell, N, T);
			if (bLightning) FxLightning(N, T);
			else if (Spell != 9) FxRamp(Spell, N, T);
		}
		if (bSpend) SpendMP(C, Spell);
		if (bQuake) FxQuake();
		for (int32 K = 0; K < (Spell == 9 ? FMath::Min(N, 1) : N); ++K)
		{
			const int32 D = MagicDamage(T[K], Spell);
			if (D == 0) FxMiss(T[K]);
			else FxNumber(T[K], D, 0x5e);
		}
		FxNumbers();
	}

	void FGame::SpellHealAll(int32 C, int32 Spell, int32 N, const uint8* T, int32 Power, bool bSpend)
	{
		FxEffect(Spell, N, T);
		FxBlink(N, T);
		if (bSpend) SpendMP(C, Spell);
		for (int32 K = 0; K < N; ++K) FxNumber(T[K], HealHP(T[K], Power), 0x69);
		FxNumbers();
	}

	void FGame::SpellBuff(int32 N, const uint8* T, int32 Which)
	{
		FxEffect(0x11 + Which, N, T);
		FxBlink(N, T);
		for (int32 K = 0; K < N; ++K)
		{
			FUnit& W = U[T[K]];
			int32 Lv = W.Level;
			if (W.Class > 8 && W.Class < 0x19) Lv += 0x1e;
			if (W.Status[Which] == 0)
			{
				W.Status[Which] = (uint8)(Rand() % 4 + 2);
				if (Which == 2)
				{
					W.HIT += 0xf;
					W.EV += 0xf;
					FxNumber(T[K], 0xf, 0x69);
				}
				else
				{
					int16& Stat = (Which == 0) ? W.AP : W.DP;
					const double F = Data.Exe.F64(Which == 0 ? 0x440210 : 0x440218);
					const int32 Bonus = (int32)((uint16)Stat * F + 1.0);
					FxNumber(T[K], Bonus, 0x69);
					Stat = (int16)(Stat + Bonus);
				}
				ExpGain += Lv * 2;
			}
			else
			{
				FxMiss(T[K]);
			}
		}
		FxNumbers();
	}

	void FGame::SpellCure(int32 N, const uint8* T, int32 Offset)
	{
		const int32 S = Offset == 0x25 ? 0x14 : 0x15;
		FxEffect(S, N, T);
		FxBlink(N, T);
		for (int32 K = 0; K < N; ++K)
		{
			FUnit& W = U[T[K]];
			int32 Lv = W.Level;
			if (W.Class > 8 && W.Class < 0x19) Lv += 0x1e;
			if (W.Raw()[Offset] == 0) { FxMiss(T[K]); continue; }
			FxNumber(T[K], HealHP(T[K], 10), 0x69);
			W.Raw()[Offset] = 0;
			ExpGain += Lv * 4;
		}
		FxNumbers();
	}

	void FGame::SpellInflict(int32 N, const uint8* T, int32 Offset)
	{
		const int32 S = Offset == 0x25 ? 0x1a : Offset == 0x26 ? 0x1b : 0x16;
		FxEffect(S, N, T);
		FxBlink(N, T);
		for (int32 K = 0; K < N; ++K)
		{
			FUnit& W = U[T[K]];
			if (W.Raw()[Offset] == 0 && W.Class != 0x19 && W.Class != 0x1a)
			{
				if (Rand() % 100 > 0x31) { FxMiss(T[K]); continue; }
				FxNumber(T[K], ApplyDamage(T[K], 10), 0x5e);
				W.Raw()[Offset] = (uint8)(Rand() % 4 + 2);
				ExpGain += W.Level * 8;
			}
			else
			{
				FxMiss(T[K]);
			}
		}
		FxNumbers();
	}

	void FGame::SpellRestore(int32 N, const uint8* T)
	{
		FxEffect(0x19, N, T);
		FxBlink(N, T);
		for (int32 K = 0; K < N; ++K)
		{
			FUnit& W = U[T[K]];
			if ((W.Flags & 0x80) == 0) { FxMiss(T[K]); continue; }
			W.Flags &= 0x7f;
			int32 Lv = W.Level;
			if (W.Class > 8 && W.Class < 0x19) Lv += 0x1e;
			ExpGain += Lv * 8;
		}
		FxNumbers();
	}

	void FGame::SpellWarp(int32 C, int32 N, const uint8* T)
	{
		if (N <= 0) return;
		CursorToUnit(T[0]);
		SpendMP(C, 0x17);
		FUnit& W = U[T[0]];
		int32 Lv = W.Level;
		if (W.Class > 8 && W.Class < 0x19) Lv += 0x1e;
		ExpGain += Lv * 10;
		Teleport(T[0], 0xff, 0xff, W.X, W.Y);
		CursorMode = 0;
		CursorTo(WarpX, WarpY);
		Teleport(T[0], WarpX, WarpY, WarpX, WarpY);
		CursorMode = 1;
	}

	void FGame::SpecialAttack(int32 C, int32 S, int32 N, const uint8* T)
	{
		if (N <= 0) return;
		const bool bTogether = S == 0x1c;
		const int32 Base = U[C].AP * (S == 0x18 ? 0xf : S == 0x1c ? 0x14 : S == 0x1d ? 0xc : 0x12) / 10;
		const int32 Fig = U[C].Type * 3 + 2;
		FAnimInfo An;
		AnimInfo(Fig, An);
		const int32 TargetBg = TargetsBg(N, T);
		const int32 Ground = CellInfo(U[C].X, U[C].Y).Attr2;
		FBattleUI& B = UI.Battle;
		SceneOpen(C, T[0], bTogether ? TargetBg : Ground);
		if (bTogether) ScenePanel(T[0]);
		SceneIntro(C, U[C].Type * 3, U[T[0]].Type * 3, !bTogether, Ground);
		SceneCast(C, S, Fig, An, bTogether ? T[0] : -1);
		for (int32 K = 0; K < N; ++K)
		{
			FUnit& W = U[T[K]];
			if (!bTogether) SceneChangeSides(T[K], W.Type * 3, TargetBg, -1, false);
			B.Defender = T[K];
			const int32 Before = W.HP, Parts = bTogether ? 8 : 1;
			const int32 Dmg = FMath::Min(ApplyDamage(T[K], Base - W.DP), Before);   // below 0 it heals, as in the original
			W.HP = (uint16)Before;
			FAnimInfo Df;
			AnimInfo(W.Type * 3, Df);
			FBattleFig Def, Atk;
			Def.Entry = W.Type * 3;
			Atk.Entry = Fig;
			int32 Hits = 0, Shake = 0, DefTick = 0;
			for (Atk.Frame = An.Start; Atk.Frame < An.Count; ++Atk.Frame)
			{
				if (An.Sfx[Atk.Frame]) Sfx(An.SfxBank, An.Sfx[Atk.Frame]);
				if (An.Hit[Atk.Frame] == 1)
				{
					Shake = 5;
					Def.bSolid = true;
					W.HP = (uint16)(Before - ++Hits * Dmg / Parts);
					ScenePanel(T[K]);
				}
				for (int32 Tk = 0; Tk < An.Dur[Atk.Frame]; ++Tk)
				{
					Def.DX = -(int32)Data.Exe.U8(0x442656 + Shake);
					B.NumFigs = 2;
					B.Figs[0] = Def;
					B.Figs[1] = Atk;
					FxShow(ToTick(1));
					if (Df.Count > 0 && ++DefTick >= Df.Dur[Def.Frame]) { DefTick = 0; Def.Frame = (Def.Frame + 1) % Df.Count; }
					if (Shake) --Shake;
					Def.bSolid = false;
				}
			}
		}
		WaitTick(6);
		SceneClose();
	}

	void FGame::GreatMagic(int32 C, int32 S)
	{
		// the caster calls and walks off, a spirit (FDOTHER[S + 0x21]) comes and the screen fills with its colour, out of which the map
		// comes back
		const int32 K = S - 0x20, Ground = CellInfo(U[C].X, U[C].Y).Attr2, Bank = Data.Exe.U8(0x442668 + K);
		const bool bStays = K == 1 || K == 2;             // the spirit stands behind its light
		FAnimInfo Cast, An;
		AnimInfo(U[C].Type * 3 + 1, Cast);
		AnimInfo(S + 0x21, An, true);
		FBattleUI& B = UI.Battle;
		SceneOpen(C, C, Ground);
		SceneIntro(C, U[C].Type * 3, -1, true, Ground);
		SceneCast(C, S, U[C].Type * 3 + 1, Cast, -1);
		WaitTick(6);
		B.NumFigs = 1;
		B.Figs[0] = FBattleFig();
		B.Figs[0].Entry = U[C].Type * 3;
		for (int32 I = 0; I < 8; ++I)
		{
			B.Figs[0].DX = I * 20;
			FxShow(ToTick(1));
		}
		B.NumFigs = 0;
		B.NumFx = 1;
		B.Fx[0] = FBattleFx();
		B.Fx[0].Entry = S + 0x21;
		for (int32 I = 8; I >= 0; --I)
		{
			B.Fx[0].X = I * 30;
			FxShow(ToTick(1));
		}
		if (bStays) B.Fx[B.NumFx++] = B.Fx[0];
		int32& Frame = B.Fx[B.NumFx - 1].Frame;
		for (Frame = 1; Frame < An.Count; ++Frame)
		{
			if ((K == 1 && Frame == 6) || (K == 2 && Frame == 2)) Sfx(Bank, 1);
			if (!bStays && Frame == 1) Sfx(Bank, 2, true);
			FxShow(ToTick(2));
		}
		auto Colour = [&](float Amount)
		{
			auto Part = [&](uint32 Table) { return (uint8)(Data.Exe.U8(Table + K) * 255 / 63); };
			UI.Flash = FLinearColor::FromSRGBColor(FColor(Part(0x44265c), Part(0x442660), Part(0x442664))).CopyWithNewOpacity(Amount);
			Touch();
		};
		Frame = FMath::Max(0, An.Count - 1);
		for (int32 I = 0; I < 11 && !bStays; ++I)
		{
			if (I % 2 == 0) Sfx(Bank, 1);
			Frame = FMath::Max(0, An.Count - 2 + (I & 1));
			FxShow(ToTick(2));
			Colour(I / 10.f);
		}
		Colour(1.f);
		B = FBattleUI();
		UI.Main = EPanel::None;
		Redraw(1);
		for (int32 I = 40; I >= 0; I -= 2)
		{
			Colour(I / 40.f);
			Delay(12);
		}
		UI.Flash = FLinearColor::Transparent;
	}

	void FGame::CastSpell(int32 C, int32 S, int32 N, uint8* T, bool bPlayer)
	{
		if (S >= 0x20)
		{
			GreatMagic(C, S);
			if (S == 0x20) SpellDamageAll(C, 0x20, N, T, false, true);
			else if (S == 0x21)
			{
				for (int32 K = 0; K < N; ++K) FMemory::Memzero(&U[T[K]].Raw()[0x25], 3);   // poison, paralysis, silence
				SpellHealAll(C, 0xd, N, T, 800, false);
			}
			else if (S == 0x22) { SpellBuff(N, T, 0); SpellBuff(N, T, 1); SpellBuff(N, T, 2); }
			else if (S == 0x23) { SpellInflict(N, T, 0x25); SpellInflict(N, T, 0x27); SpellInflict(N, T, 0x26); }
		}
		else if (S > 0x1b || (S == 0x18 && bPlayer)) SpecialAttack(C, S, N, T);
		else if (bPlayer ? S < 9 : S < 10 && QuickBattle == 0) SceneSpell(C, S, S == 9 ? FMath::Min(N, 1) : N, T, true);
		else
		{
			if (bPlayer) FxBorder(S);
			MapSpell(C, S, N, T);
		}
	}

	void FGame::MapSpell(int32 C, int32 S, int32 N, const uint8* T)
	{
		switch (S)
		{
		case 0: case 1: case 2: case 3: case 8: case 9: case 10: case 11: case 12:
			SpellDamageAll(C, S, N, T, true, false);
			break;
		case 4: case 5: case 6: case 7:
			SpellDamageAll(C, S, N, T, true, true);
			break;
		case 13: case 14: case 15: case 16: case 24:
		{
			static const uint8 Light[4][2] = { { 1, 2 }, { 2, 4 }, { 8, 4 }, { 6, 6 } };
			const int32 Sp = FMath::Min(S, 16);
			const uint8* P = Data.Spell(Sp);
			FxPillar(CurX, CurY, Light[Sp - 13][0], Light[Sp - 13][1], true);
			SpellHealAll(C, Sp, N, T, (int16)(P[0] | (P[1] << 8)), true);
			break;
		}
		case 17: SpendMP(C, 0x12); SpellBuff(N, T, 0); break;
		case 18: SpendMP(C, 0x12); SpellBuff(N, T, 1); break;
		case 19: SpendMP(C, 0x13); SpellBuff(N, T, 2); break;
		case 20: SpendMP(C, 0x14); SpellCure(N, T, 0x25); break;
		case 21: SpendMP(C, 0x15); SpellCure(N, T, 0x26); break;
		case 22: SpendMP(C, 0x16); SpellInflict(N, T, 0x27); break;
		case 23: SpellWarp(C, N, T); break;
		case 25: SpendMP(C, 0x19); SpellRestore(N, T); break;
		case 26: SpendMP(C, 0x1a); SpellInflict(N, T, 0x25); break;
		case 27: SpendMP(C, 0x1b); SpellInflict(N, T, 0x26); break;
		default: break;
		}
	}

	// ------------------------------------------------------------------ items
	void FGame::UseItem(int32 I, int32 Slot, int32 N, uint8* T)
	{
		const uint8 ItemId = SlotItem(I, Slot);
		const uint8* It = Data.Item(ItemId);
		const int32 Power = It[0xe] | (It[0xf] << 8);
		const uint8 Use = It[0xd];
		bool bConsume = true;
		auto Perm = [&](int32 Offset, int32 Effect)
		{
			if (N <= 0) return;
			FxEffect(Effect, N, T);
			FxBlink(N, T);
			int16* P = reinterpret_cast<int16*>(&U[T[0]].Raw()[Offset]);
			*P = (int16)(*P + Power);
			FxNumber(T[0], Power, 0x5e);
			FxNumbers();
			RecalcStats(I);
		};
		switch (Use)
		{
		case 5: SpellHealAll(I, 0xd, N, T, Power, false); break;
		case 0xd: SpellHealAll(I, 0xd, N, T, Power, false); bConsume = false; break;
		case 6: SpellCure(N, T, 0x25); break;
		case 7: SpellCure(N, T, 0x26); break;
		case 8: Perm(0x37, 0x11); break;
		case 9: Perm(0x39, 0x12); break;
		case 0xa: Perm(0x3e, 0x13); break;
		case 0xb:
			FxEffect(0xd, N, T);
			FxBlink(N, T);
			for (int32 K = 0; K < N; ++K)
			{
				if (U[T[K]].MPMax == 0) FxMiss(T[K]);
				else FxNumber(T[K], HealMP(T[K], Power), 0x69);
			}
			FxNumbers();
			break;
		case 0xc: SpellBuff(N, T, 2); bConsume = false; break;
		case 0xe: SpellInflict(N, T, 0x26); bConsume = false; break;
		case 0xf: SpellBuff(N, T, 1); bConsume = false; break;
		case 0x10: SpellBuff(N, T, 0); bConsume = false; break;
		case 0x11: Perm(0x42, 0xd); break;
		case 0x12: Perm(0x46, 0xd); break;
		case 0x13:
		{
			if (N > 0)
			{
				const uint8 SaveExp = U[T[0]].Exp;
				Perm(0x3b, 0x13);
				U[T[0]].Exp = SaveExp;
			}
			break;
		}
		case 0x14: case 0x18: SpellDamageAll(I, Power, N, T, false, false); bConsume = false; break;
		case 0x15: SpellDamageAll(I, Power, N, T, false, true); bConsume = false; break;
		case 0x16: SpellInflict(N, T, 0x27); bConsume = false; break;
		case 0x17: SpellWarp(I, N, T); bConsume = false; break;
		default: bConsume = false; break;
		}
		if (bConsume) RemoveItem(I, Slot);
		ExpGain = 0;
		uint8 Drops[300];
		const int32 ND = CollectDrops(Drops, 0);
		DeathCheck();
		GiveDrops(I, ND, Drops);
	}

	// ------------------------------------------------------------------ item menu
	int32 FGame::ItemMenu(int32 I)
	{
		static const int32 Labels[4] = { 8, 9, 10, 11 };
		int32 Disabled[4] = { 0, 0, 0, 0 };
		if (CountItems(I) == 0) return -1;
		if (RangeTargets(CurX, CurY, nullptr, 1, 1, 3) == 0) Disabled[1] = 1;
		ClearOverlay();
		const int32 R = CrossMenu(Labels, Disabled);
		Redraw(0);
		const int32 SX = CurX, SY = CurY;
		if (R == -1) return -1;
		if (MenuSel == 0)
		{
			while (true)
			{
				if (!PickItem(I, true)) return 0;
				const int32 Slot = MenuSel;
				const uint8* It = Data.Item(SlotItem(I, Slot));
				uint8 List[100];
				CursorMode = It[0x12] + 2;
				int32 N = RangeTargets(CurX, CurY, List, It[0x10], It[0xd] == 0x17 ? 1 : 0, It[0x15]);
				int32 T = TargetSelect(It[0x15], N, List);
				ClearOverlay();
				CursorMode = 1;
				N = RangeTargets(CurX, CurY, List, It[0x12], 0, It[0x15]);
				ClearOverlay();
				if (It[0xd] == 0x17)
				{
					const FUnit& W = U[I];
					if (W.Id != 0x18 || W.MPMax < 0x14) T = -1;
					if (T != -1) T = TargetSelect(6, List[0], nullptr);
					if (T != -1)
					{
						WarpX = CurX;
						WarpY = CurY;
						CursorMode = 0;
						CursorToUnit(I);
						CursorMode = 1;
					}
				}
				if (T != -1)
				{
					UseItem(I, Slot, N, List);
					MarkActed(I);
					return 1;
				}
				CursorMode = 0;
				CursorToUnit(I);
				CursorMode = 1;
			}
		}
		if (MenuSel == 1)
		{
			if (PickItem(I, false))
			{
				const int32 Slot = MenuSel;
				uint8 List[100];
				const int32 N = RangeTargets(CurX, CurY, List, 1, 1, 3);
				const int32 T = TargetSelect(3, N, List);
				const int32 D = UnitAtCursor();
				ClearOverlay();
				CursorTo(SX, SY);
				if (T != -1 && D != -1)
				{
					const uint8 Item = SlotItem(I, Slot);
					if (AddItem(D, Item) == -1)
					{
						if (PickItem(D, false))
						{
							const uint8 Other = SlotItem(D, MenuSel);
							RemoveItem(D, MenuSel);
							AddItem(D, Item);
							RemoveItem(I, Slot);
							AddItem(I, Other);
							ActedFlag = 1;
						}
					}
					else
					{
						RemoveItem(I, Slot);
						ActedFlag = 1;
					}
				}
			}
			RecalcStats(I);
			return 0;
		}
		if (MenuSel == 2) { EquipMenu(I); return 0; }
		if (PickItem(I, false)) RemoveItem(I, MenuSel);
		RecalcStats(I);
		return 0;
	}

	int32 FGame::MagicMenu(int32 I)
	{
		uint8 Spells[40];
		const int32 NS = SpellList(I, Spells);
		StatusOpen(I, true);
		MenuSel = 0;
		int32 Pick = 0;
		do Pick = StatusPick(I, true, NS);
		while (Pick == 0 || (Pick == 1 && Data.Spell(Spells[MenuSel])[5] > U[I].MP));
		StatusClose(false);
		if (Pick == -1) return -1;
		const int32 S = Spells[MenuSel];
		const uint8* Sp = Data.Spell(S);
		CursorMode = Sp[4] + 2;
		const int32 Range = Sp[3];
		uint8 List[100];
		int32 N = 0;
		int32 T;
		if (Range == 0 || S != 0x17)
		{
			if (Range == 0)
			{
				CursorMode = 1;
				N = RangeTargets(CurX, CurY, List, Sp[4], 0, 0);
				T = TargetSelect(N == 0 ? 5 : 4, 0, List);
			}
			else
			{
				N = RangeTargets(CurX, CurY, List, Range, 0, Sp[6]);
				const int32 SX = CurX, SY = CurY;
				T = TargetSelect(Sp[6], N, List);
				ClearOverlay();
				if (S == 0x1e) N = LineTargets(CurX, CurY, List, SX, SY, Range - 0x10, 1);
				else N = RangeTargets(CurX, CurY, List, Sp[4], 0, Sp[6]);
			}
		}
		else
		{
			N = RangeTargets(CurX, CurY, List, Range, 1, Sp[6]);
			T = TargetSelect(Sp[6], N, List);
			ClearOverlay();
			N = RangeTargets(CurX, CurY, List, Sp[4], 0, Sp[6]);
			ClearOverlay();
			if (T != -1) T = TargetSelect(6, List[0], nullptr);
			if (T != -1)
			{
				WarpX = CurX;
				WarpY = CurY;
				CursorMode = 0;
				CursorToUnit(I);
				CursorMode = 1;
			}
		}
		ClearOverlay();
		if (T == -1)
		{
			CursorMode = 0;
			CursorToUnit(I);
			CursorMode = 1;
			return 0;
		}
		CursorMode = 0;
		Redraw(0);
		CastSpell(I, S, N, List, true);
		uint8 Drops[300];
		const int32 ND = CollectDrops(Drops, 0);
		DeathCheck();
		GiveDrops(I, ND, Drops);
		CursorMode = 1;
		return 1;
	}
}
