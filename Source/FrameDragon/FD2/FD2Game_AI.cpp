#include "FD2Game.h"

namespace FD2
{
	void FGame::AITurn(int32 I, int32 Side)
	{
		FUnit& W = U[I];
		if (W.Flags & 5) return;
		const int32 Mode = W.AI & 0xf;
		const int32 A1 = W.AIArg1, A2 = W.AIArg2, A3 = W.AIArg3;

		auto Approach = [&]()
		{
			// LAB_00404b05
			if (AIApproachAny(I, Side)) return;
			if (!AIApproachNearest(I, Side)) RestHealAI(I);
		};

		switch (Mode)
		{
		case 0:
			if (AIDecide(I, Side) == 0) Approach();
			break;
		case 1:
			if (AIDecide(I, Side) == 0 && !AIApproachAny(I, Side)) RestHealAI(I);
			break;
		case 2:
			if (AIDecide(I, Side) == 0) { AIEvalAttack(I, Side); RestHealAI(I); }
			break;
		case 3:
		{
			if (AIDecide(I, Side) != 0) break;
			const int32 T = FindUnitById(A1);
			if (T != -1)
			{
				CursorToUnit(I);
				if (!MoveToward(U[T].X, U[T].Y, I, Side)) RestHealAI(I);
				CursorMode = 0;
				break;
			}
			Approach();
			break;
		}
		case 4:
			CursorMode = 0;
			CursorToUnit(I);
			if (!MoveToward(A1, A2, I, Side)) RestHealAI(I);
			break;
		case 5:
		{
			if (AIDecide(I, Side) != 0) break;
			CursorMode = 0;
			CursorToUnit(I);
			int32 CX = 0, CY = 0;
			if (Flags32[A3 & 0x1f] == 0 && FindChestTile(A3, CX, CY) == 0)
			{
				if (!MoveToward(CX, CY, I, Side)) RestHealAI(I);
				if (W.X == CX && W.Y == CY)
				{
					const uint8* E = &State[0x53 + A3 * 3];
					const uint8 T = E[0];
					const uint16 V = (uint16)(E[1] | (E[2] << 8));
					if (T < 2)
					{
						W.DropType = T;
						W.DropValue = V;
						if (T == 0) AddItem(I, V);
					}
					Flags32[A3 & 0x1f] = 1;
					Sfx(1, 0xc);
					ApplyOpenedChests();
					W.AI = 7;
				}
				break;
			}
			Approach();
			break;
		}
		case 7:
			CursorMode = 0;
			CursorToUnit(I);
			if (!MoveToward(A1, A2, I, Side)) RestHealAI(I);
			if (W.X == A1 && W.Y == A2) Remove(I);
			break;
		case 8:
			return;
		case 9:
		{
			const int32 T = FindUnitById(A1);
			if (T == -1)
			{
				if (AIDecide(I, Side) == 0) Approach();
				break;
			}
			CursorToUnit(I);
			if (!MoveToward(U[T].X, U[T].Y, I, Side)) RestHealAI(I);
			break;
		}
		case 10:
			if (AIDecide(I, Side) != 0) break;
			CursorMode = 0;
			CursorToUnit(I);
			if (!MoveToward(A1, A2, I, Side)) RestHealAI(I);
			break;
		case 0xb:
			AIEvalMagic(I, Side);
			if (AiMagicScore > 5) AICastMagic(I, Side);
			AIEvalAttack(I, Side);
			if (AiAtkScore < 6) { if (!AIApproachAny(I, Side)) RestHealAI(I); }
			else AIAttack(I, Side);
			break;
		default:
			break;
		}
		// LAB_00404e5a
		CheckEventTile(W.X, W.Y, 1);
		MarkActed(I);
		ResetFacing();
		Redraw(0);
	}

	bool FGame::AIApproachNearest(int32 I, int32 Side)
	{
		const int32 X = U[I].X, Y = U[I].Y;
		int32 Best = 0xffff, TX = -1, TY = -1;
		for (int32 K = 0; K < NU; ++K)
		{
			const FUnit& W = U[K];
			if ((Side == 0 && W.Side != 0) || (Side != 0 && W.Side == 0))
			{
				const int32 D = FMath::Abs(X - W.X) + FMath::Abs(Y - W.Y);
				if (D < Best) { Best = D; TX = W.X; TY = W.Y; }
			}
		}
		if (TX == -1) return false;
		if (TX == X && TY == Y) return false;
		CursorMode = 0;
		CursorToUnit(I);
		const bool bMoved = MoveToward(TX, TY, I, Side);
		CursorMode = 1;
		return bMoved;
	}

	bool FGame::AIApproachAny(int32 I, int32 Side)
	{
		const int32 X = U[I].X, Y = U[I].Y;
		int32 Cls = U[I].Class;
		if (IsFlying(I)) Cls = 0x13;
		if (U[I].Id == 0x1c) Cls = 1;
		uint8 Out[64] = { 0 };
		MarkBlockers(Side);
		const int32 R = FindPath(Data.TerrainCost(Cls), X, Y, 0x1c, Out, 0, 0, 2);
		ClearOverlay();
		if (R == 0xff) return false;
		if (Out[0] == X && Out[1] == Y) return false;
		CursorMode = 0;
		CursorToUnit(I);
		const bool bMoved = MoveToward(Out[0], Out[1], I, Side);
		CursorMode = 1;
		return bMoved;
	}

	int32 FGame::AIEvalAttack(int32 I, int32 Side)
	{
		FUnit& W = U[I];
		const int32 AP = (uint16)W.AP, DP = (uint16)W.DP;
		const int32 TargetSide = (Side == 0) ? 1 : 0;
		AiAtkScore = 0;
		int32 BestVal = 0;
		const int32 Wp = FindEquipped(I, 0);
		if (Wp == -1) return 0;
		const uint8* It = Data.Item(SlotItem(I, Wp));
		const int32 MinR = It[0xb], MaxR = It[0xc];
		const int32 Cls = IsFlying(I) ? 0x13 : W.Class;
		MarkBlockers(Side);
		RangeFill(Data.TerrainCost(Cls), W.X, W.Y, W.MV);
		ClearOverlayAtUnits(I, Side);
		TArray<uint8> Cells;
		const int32 NC = CollectReachable(Cells);
		ClearOverlay();
		for (int32 C = 0; C < NC; ++C)
		{
			const int32 CX = Cells[C * 2], CY = Cells[C * 2 + 1];
			int32 MyAP = AP, MyDP = DP;
			if (IsFlying(I))
			{
				const FCell Ce = CellInfo(CX, CY);
				MyAP = AP + Data.Exe.S32(0x441a12 + Ce.Terrain * 4) * AP / 100;
				MyDP = DP + Data.Exe.S32(0x441a2a + Ce.Terrain * 4) * DP / 100;
			}
			uint8 List[100];
			const int32 N = RangeTargets(CX, CY, List, MaxR, MinR, TargetSide);
			ClearOverlay();
			for (int32 K = 0; K < N; ++K)
			{
				const int32 T = List[K];
				const FUnit& Q = U[T];
				int32 TAP = (uint16)Q.AP, TDP = (uint16)Q.DP;
				if (IsFlying(T))
				{
					const FCell Ce = CellInfo(Q.X, Q.Y);
					TAP = TAP + Data.Exe.S32(0x441a12 + Ce.Terrain * 4) * TAP / 100;
					TDP = TDP + Data.Exe.S32(0x441a2a + Ce.Terrain * 4) * TDP / 100;
				}
				int32 Val = MyAP - TDP;
				int32 Pri = (Val < 3) ? 0 : 8;
				if ((int32)Q.HP < Val) { Val *= 2; Pri = 0x12; }
				if (CanCounterAI(T, CX, CY) == 1) Val += (MyDP - TAP);
				if (Q.Id == 0) Val = (Val * 3) / 2;
				if (AiAtkScore < Pri || (Pri == AiAtkScore && BestVal < Val))
				{
					AiAtkX = CX;
					AiAtkY = CY;
					AiAtkTarget = T;
					AiAtkScore = Pri;
					BestVal = Val;
				}
			}
		}
		return 0;
	}

	bool FGame::MoveToward(int32 TX, int32 TY, int32 I, int32 Side)
	{
		FUnit& W = U[I];
		const int32 Mv = W.MV;
		const int32 X = W.X, Y = W.Y;
		int32 Cls = W.Class;
		if (IsFlying(I)) Cls = 0x13;
		if (W.Id == 0x1c) Cls = 1;
		const uint8* Cost = Data.TerrainCost(Cls);
		uint8 Dirs[64] = { 0 };
		MarkBlockers(Side);
		int32 N = FindPath(Cost, X, Y, Mv, Dirs, TX, TY, 0);
		if (N == 0xff)
		{
			ClearOverlay();
			N = FindPath(Cost, X, Y, 0x1c, Dirs, TX, TY, 1);
			if (N != 0xff)
			{
				ClearOverlay();
				MarkBlockers(Side);
				RangeFill(Cost, X, Y, Mv);
				int32 PX = X, PY = Y, LX = TX, LY = TY;
				for (int32 K = 0; K < N; ++K)
				{
					switch (Dirs[K])
					{
					case 0: ++PY; break;
					case 1: --PX; break;
					case 2: --PY; break;
					default: ++PX; break;
					}
					if (PX >= 0 && PY >= 0 && PX < MapW && PY < MapH && Cell(PX, PY)[3] != 0xff) { LX = PX; LY = PY; }
				}
				TX = LX;
				TY = LY;
			}
		}
		ClearOverlay();
		MarkBlockers(Side);
		RangeFill(Cost, X, Y, Mv);
		ClearOverlayAtUnits(I, Side);
		TArray<uint8> Cells;
		const int32 NC = CollectReachable(Cells);
		int32 BX = TX, BY = TY, Best = 0xff, BestDiag = 0xff;
		for (int32 C = 0; C < NC; ++C)
		{
			const int32 CX = Cells[C * 2], CY = Cells[C * 2 + 1];
			const int32 DX = FMath::Abs(CX - TX), DY = FMath::Abs(CY - TY);
			const int32 D = DX + DY;
			const int32 Diag = FMath::Abs(DX - DY);
			if (D < Best || (D == Best && Diag < BestDiag))
			{
				BestDiag = Diag;
				BX = CX;
				BY = CY;
				Best = D;
			}
		}
		ClearOverlay();
		MarkBlockers(Side);
		const int32 Steps = FindPath(Cost, X, Y, Mv, Dirs, BX, BY, 0);
		ClearOverlay();
		if (Steps != 0 && Steps != 0xff) WalkDirs(I, Dirs, Steps);
		return Steps != 0 && Steps != 0xff;
	}

	int32 FGame::AIDecide(int32 I, int32 Side)
	{
		AIEvalAttack(I, Side);
		AIEvalMagic(I, Side);
		AIEvalItems(I, Side);
		const bool bNoMagicPref = (U[I].AI & 0x40) == 0;
		const int32 AP = (uint16)U[I].AP;
		const int32 TDP = (uint16)U[AiAtkTarget].DP;
		const int32 A = AiAtkScore, M = AiMagicScore, T = AiItemScore;
		if (A < 6 && M < 6 && T < 6) return 0;
		auto Cast = [&]() { AICastMagic(I, Side); CursorMode = 0; return 1; };
		auto UseIt = [&]() { AIUseItem(I, Side); CursorMode = 0; return 1; };
		if (A <= M || A <= T)
		{
			if (A == M && T < A)
			{
				const uint8* Sp = Data.Spell(AiSpell);
				const int32 Power = (int16)(Sp[0] | (Sp[1] << 8));
				if (AiSpell < 0xb) { if (AP - TDP <= Power) return Cast(); }
				else if (bNoMagicPref) return Cast();
			}
			else
			{
				if (A != T || A <= M)
				{
					if (M <= A || M < T)
					{
						if (T <= A) { CursorMode = 0; return 1; }
						if (T <= M) { CursorMode = 0; return 1; }
						return UseIt();
					}
					return Cast();
				}
				if (bNoMagicPref) return UseIt();
			}
		}
		AIAttack(I, Side);
		CursorMode = 0;
		return 1;
	}

	int32 FGame::AIUseItem(int32 I, int32 Side)
	{
		FUnit& W = U[I];
		const uint8 ItemId = SlotItem(I, AiItemSlot);
		MenuSel = ItemId;   // the original keeps it there
		const uint8* It = Data.Item(ItemId);
		const int32 TSide = (Side == 0) ? (It[0x11] == 0 ? 1 : 0) : It[0x11];
		CursorToUnit(I);
		const int32 R = It[0x10];
		uint8 List[100];
		int32 N;
		if (R < 0x10) N = RangeTargets(AiItemX, AiItemY, List, It[0x12], 0, TSide);
		else N = LineTargets(AiItemX, AiItemY, List, W.X, W.Y, R - 0x10, 0);
		ClearOverlay();
		Delay(200);
		CursorMode = It[0x12] + 2;
		if (R < 0x10)
		{
			CursorTo(AiItemX, AiItemY);
		}
		else
		{
			if (N > 0) FaceTowards(I, List[0]);
			Redraw(1);
			WaitTick(3);
			SceneAttackAlone(I, N);   // the original never sets its frame counter, it still holds the number of targets
			FxCircle(I, 0x50, -4);
			Delay(200);
			DimTo(0x40, 4);
			CursorMode = 6;
			const int32 L = R - 0x10;
			AiItemX = FMath::Clamp(CurX + L * (AiItemX - CurX), 0, MapW - 1);
			AiItemY = FMath::Clamp(CurY + (AiItemY - CurY) * L, 0, MapH - 1);
			FieldCursorPhase = 0;
			CursorTo(AiItemX, AiItemY);
			CursorMode = 0;
			for (FieldCursorPhase = 1; FieldCursorPhase < 9; ++FieldCursorPhase) { Redraw(1); WaitTick(1); }   // the line goes out
			FieldCursorPhase = -1;
			ClearOverlay();
			WaitTick(2);
			if (N > 0) CursorToUnit(List[0]);
		}
		UseItem(I, AiItemSlot, N, List);
		ResetFacing();
		ExpGain = 0;
		return 0;
	}

	int32 FGame::AICastMagic(int32 I, int32 Side)
	{
		const uint8* Sp = Data.Spell(AiSpell);
		const int32 TSide = (Side == 0) ? (Sp[6] == 0 ? 1 : 0) : Sp[6];
		if (AiMagicScore < 6) return 0;
		CursorToUnit(I);
		uint8 List[100];
		const int32 N = RangeTargets(AiMagicX, AiMagicY, List, Sp[4], 0, TSide);
		ClearOverlay();
		Delay(200);
		CursorMode = Sp[4] + 2;
		CursorTo(AiMagicX, AiMagicY);
		CursorMode = 0;
		Redraw(0);
		CastSpell(I, AiSpell, N, List, false);
		uint8 Drops[300];
		const int32 ND = CollectDrops(Drops, 1);
		Redraw(0);
		DeathCheck();
		GiveDrops(AiAtkTarget, ND, Drops);
		Redraw(0);
		ExpGain = 0;
		CursorMode = 0;
		return 1;
	}

	int32 FGame::AIAttack(int32 I, int32 Side)
	{
		CursorMode = 0;
		CursorToUnit(I);
		MoveToward(AiAtkX, AiAtkY, I, Side);
		CursorMode = 1;
		CursorToUnit(AiAtkTarget);
		const int32 T = AiAtkTarget;
		FaceTowards(I, T);
		Battle(I, T);
		ResetFacing();
		uint8 Drops[300];
		const int32 ND = CollectDrops(Drops, 0);
		Redraw(0);
		DeathCheck();
		GiveDrops(T, ND, Drops);
		Redraw(0);
		GainExp(T);
		return 1;
	}

	int32 FGame::AIEvalItems(int32 I, int32 Side)
	{
		AiItemScore = 0;
		const FUnit& W = U[I];
		const int32 X = W.X, Y = W.Y;
		const int32 NI = CountItems(I);
		for (int32 S = 0; S < NI; ++S)
		{
			const uint8 ItemId = W.Slot[S].Item;
			const uint8* It = Data.Item(ItemId);
			if (!It || It[0xd] == 0) continue;
			const int32 R = It[0x10];
			const int32 RR = R > 0xf ? 1 : R;
			RangeTargets(X, Y, nullptr, RR, R > 0xf ? 1 : 0, 0);
			TArray<uint8> Cells;
			const int32 NC = CollectReachable(Cells);
			ClearOverlay();
			for (int32 C = 0; C < NC; ++C)
			{
				const int32 CX = Cells[C * 2], CY = Cells[C * 2 + 1];
				const int32 TSide = (Side == 0) ? (It[0x11] == 0 ? 1 : 0) : It[0x11];
				uint8 List[100];
				int32 N;
				if (R < 0x10) N = RangeTargets(CX, CY, List, It[0x12], 0, TSide);
				else N = LineTargets(CX, CY, List, X, Y, R - 0x10, 0);
				ClearOverlay();
				if (N != 0)
				{
					const int32 Sc = AIItemScore(ItemId, N, List);
					if (AiItemScore < Sc)
					{
						AiItemScore = Sc;
						AiItemX = CX;
						AiItemY = CY;
						AiItemSlot = S;
					}
				}
			}
		}
		return 0;
	}

	int32 FGame::AIItemScore(int32 Item, int32 N, const uint8* T)
	{
		const uint8* It = Data.Item(Item);
		int32 Power = It[0xe] | (It[0xf] << 8);
		const uint8 Use = It[0xd];
		int32 Score = 0;
		if (Use == 5 || Use == 0xd)
		{
			for (int32 K = 0; K < N; ++K)
			{
				const FUnit& W = U[T[K]];
				int32 V;
				if (W.HPMax / 3 < W.HP) V = (W.HPMax / 2 < W.HP) ? 0 : 3;
				else V = 8;
				if (W.AI & 0x80) V *= 3;
				Score += V;
			}
		}
		else if (Use == 0x14 || Use == 0x15 || Use == 0x18)
		{
			const uint8* Sp = Data.Spell(Power);
			if (Use != 0x18 && Sp) Power = (uint16)(Sp[0] | (Sp[1] << 8));
			for (int32 K = 0; K < N; ++K) Score += (Power < U[T[K]].HP) ? 8 : 0x12;
		}
		return Score;
	}

	int32 FGame::AIEvalMagic(int32 I, int32 Side)
	{
		AiMagicScore = 0;
		const uint8* Cost0 = Data.TerrainCost(0);
		const FUnit& W = U[I];
		const int32 X = W.X, Y = W.Y;
		const int32 MP = W.MP;
		uint8 Spells[40];
		const int32 NS = SpellList(I, Spells);
		int32 BestPower = 0;
		if (NS == 0 || W.Status[5] != 0) return 0;
		for (int32 K = 0; K < NS; ++K)
		{
			const uint8* Sp = Data.Spell(Spells[K]);
			if (Sp[5] > MP) continue;
			RangeFill(Cost0, X, Y, Sp[3]);
			TArray<uint8> Cells;
			const int32 NC = CollectReachable(Cells);
			ClearOverlay();
			for (int32 C = 0; C < NC; ++C)
			{
				const int32 CX = Cells[C * 2], CY = Cells[C * 2 + 1];
				const int32 TSide = (Side == 0) ? (Sp[6] == 0 ? 1 : 0) : Sp[6];
				uint8 List[100];
				const int32 N = RangeTargets(CX, CY, List, Sp[4], 0, TSide);
				ClearOverlay();
				if (N == 0) continue;
				const int32 Sc = AIMagicScore(Spells[K], N, List);
				const int32 Power = (uint16)(Sp[0] | (Sp[1] << 8));
				if (AiMagicScore < Sc || (Sc == AiMagicScore && BestPower < Power))
				{
					AiMagicX = CX;
					AiMagicY = CY;
					AiSpell = Spells[K];
					BestPower = Power;
					AiMagicScore = Sc;
				}
			}
		}
		return 0;
	}

	int32 FGame::AIMagicScore(int32 Spell, int32 N, const uint8* T)
	{
		const uint8* Sp = Data.Spell(Spell);
		const int32 Power = (uint16)(Sp[0] | (Sp[1] << 8));
		int32 Score = 0;
		auto Count = [&](int32 Offset, int32 Per)
		{
			int32 S = 0;
			for (int32 K = 0; K < N; ++K) if (U[T[K]].Raw()[Offset] == 0) S += Per;
			return S;
		};
		if (Spell < 0xd)
		{
			for (int32 K = 0; K < N; ++K)
			{
				if (Spell < 10 || !IsFlying(T[K]))
				{
					const FUnit& W = U[T[K]];
					int32 V = ((int32)W.HP < Power) ? 0x18 : 8;
					if (W.Id == 0) V = (int32)(V * Data.Exe.F64(0x440144));
					Score += V;
				}
			}
			return Score;
		}
		if (Spell < 0x11)
		{
			for (int32 K = 0; K < N; ++K)
			{
				const FUnit& W = U[T[K]];
				int32 V;
				if (W.HP < W.HPMax / 3) V = 8;
				else if (W.HP < W.HPMax / 2) V = 3;
				else V = 0;
				if (W.AI & 1) V <<= 1;
				Score += V;
			}
			return Score;
		}
		if (Spell < 0x14) return Count(Spell + 0x11, 3);
		if (Spell == 0x14) { for (int32 K = 0; K < N; ++K) if (U[T[K]].Status[3] != 0) Score += 6; return Score; }
		if (Spell == 0x15) { for (int32 K = 0; K < N; ++K) if (U[T[K]].Status[4] != 0) Score += 6; return Score; }
		if (Spell == 0x16)
		{
			for (int32 K = 0; K < N; ++K) if (U[T[K]].Status[5] == 0 && SpellList(T[K], nullptr) != 0) Score += 6;
			return Score;
		}
		if (Spell == 0x1a) return Count(0x25, 4);
		if (Spell == 0x1b) return Count(0x26, 4);
		return 0;
	}
}
