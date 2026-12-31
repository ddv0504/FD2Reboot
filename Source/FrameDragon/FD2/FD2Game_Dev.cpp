// Remake (user 12/31 "개발 모드로 지정한 스테이지를 바로 갈수있는 옵션, 그리고 빨리감기 등 편의 기능"): what the development menu (Game/FD2DevMenu) does to the game.
// Nothing here runs unless that menu, F5 / F9 or -FD2Stage= asks for it.
#include "FD2Game.h"

namespace FD2
{
	static constexpr int32 LastPlain = 24, FirstPromoted = 16;
	static const uint8 PartyLevel[30] = { 1, 3, 4, 5, 7, 8, 9, 11, 13, 15, 17, 19, 21, 22, 23, 24, 2, 3, 5, 6, 8, 9, 11, 12, 14, 16, 18, 20, 22, 24 };

	void FGame::DevLevel(FUnit& W, int32 Level)
	{
		// the middle of what GainExp rolls, without its texts
		const uint8* G = Data.Growth(W.Type);
		const int32 N = Level - W.Level;
		if (N <= 0) return;
		auto Grow = [&](int32 K) { return N * (2 * G[K] + FMath::Max(0, G[K + 1] - G[K] - 1)) / 2; };
		W.APBase += (int16)Grow(0);
		W.DPBase += (int16)Grow(2);
		W.DXBase += (int16)Grow(4);
		W.HPMax += (uint16)Grow(6);
		W.MPMax += (uint16)Grow(8);
		const uint8* L = G[10] != 0xff ? Data.SpellLearn(G[10]) : nullptr;
		for (int32 K = 0; K < 6 && L; ++K)
			if (L[K * 2] > W.Level && L[K * 2] <= Level) W.Spells[L[K * 2 + 1] / 8] |= (uint8)(1 << L[K * 2 + 1] % 8);
		W.Level = (uint8)Level;
		W.HP = W.HPMax;
		W.MP = W.MPMax;
	}

	void FGame::DevParty(int32 S)
	{
		// everybody who can have joined by then (StageOutro), as strong as the chapter wants, with the arms the towns have sold so far
		static const struct { uint8 After, Type; } Joined[] = {
			{ 0, 0 }, { 0, 9 }, { 0, 4 }, { 0, 0x1e }, { 0, 1 }, { 1, 8 }, { 2, 2 }, { 4, 10 }, { 5, 13 }, { 6, 12 }, { 7, 5 }, { 9, 11 }, { 9, 6 }, { 10, 14 }, { 11, 17 }, { 12, 3 },
			{ 14, 15 }, { 15, 18 }, { 16, 16 }, { 17, 21 }, { 17, 7 }, { 19, 25 }, { 19, 28 }, { 20, 24 }, { 20, 23 }, { 22, 22 }, { 22, 19 }, { 24, 26 }, { 24, 29 } };
		NumRoster = 0;
		Gold = 5000 * S;
		U = RosterUnits;
		for (const auto& J : Joined)
		{
			if (J.After >= S) break;
			const int32 I = NumRoster;
			JoinParty(J.Type);
			FUnit& W = U[I];
			const bool bLater = S >= FirstPromoted;
			if (W.Type == 0x1e) DevLevel(W, bLater ? LastPlain + PartyLevel[S] : PartyLevel[S]);      // goes on to 99
			else if (W.Class > 8) { if (bLater) DevLevel(W, PartyLevel[S]); }                        // came as a promoted one
			else
			{
				DevLevel(W, bLater ? LastPlain : PartyLevel[S]);
				if (bLater)
				{
					W.Type += 0x20;                              // ChurchPromote, Promote
					W.Class = Data.Promotion(W.Type)[0];
					W.MV += Data.Promotion(W.Type)[1];
					W.Level = 0;
					DevLevel(W, PartyLevel[S]);
				}
			}
			for (int32 Slot = 0; Slot < 2; ++Slot)
			{
				const int32 Stat = Slot ? 5 : 1;
				auto Worth = [&](int32 Item) { const uint8* It = Data.Item(Item); return (int32)(int16)(It[Stat] | It[Stat + 1] << 8); };
				const bool bFits = CanEquip(I, W.Slot[Slot].Item);
				const uint8 Kind = Data.Item(W.Slot[Slot].Item)[0];
				int32 Best = bFits ? Worth(W.Slot[Slot].Item) : -1;
				for (int32 T = 1; T <= S; ++T)
				{
					if (!HasTown(T)) continue;
					const uint8* Arms = Data.Town(T) + 3;
					for (int32 K = 0; K < 12 && Arms[K] != 0xff; ++K)
					{
						if ((Arms[K] > 0x7f) != (Slot == 1) || !CanEquip(I, Arms[K]) || (bFits && !Slot && Data.Item(Arms[K])[0] != Kind) || Worth(Arms[K]) <= Best) continue;
						Best = Worth(Arms[K]);
						W.Slot[Slot].Item = Arms[K];
					}
				}
			}
			RecalcRoster(I);
		}
		if (S > 20 && NumRoster) AddItem(0, 100);                // the way to the last chapters (StageOutro 20 and 26)
		U = BattleUnits;
	}

	int32 FGame::DevStart()
	{
		const int32 S = FMath::Clamp(DevStage, 0, 29);
		DevStage = -1;
		// the jump may have come from anywhere
		ExactSpawn = FadeWalk = 0;
		PendingEvent = 0xff;
		DuelBg = 0;
		bCineSkippable = bCineSkipped = false;
		if (!bDevOwnParty || NumRoster == 0) DevParty(S);
		for (int32 R = 0; R < NumRoster; ++R) RosterUnits[R].Flags = 0;
		HealRosterFull();
		Stage = S;
		PanelEnabled = 0;
		const int32 R = bDevTown && S > 0 ? InterStage() : 0;
		if (R == 0)
		{
			if (S == 0) NumRoster = 0;                           // they join in the prologue
			StageIntro(Stage);
			Music(Data.Exe.U8(0x441e63 + Stage));
		}
		PanelEnabled = 1;
		FlushKeys();
		return R;
	}

	void FGame::DevDo(const FString& What)
	{
		// only while the map waits for the player (FFD2Host::PollDebug)
		if (What == TEXT("save")) { SaveBattle(); return; }
		if (What == TEXT("load")) { LoadBattle(); return; }
		if (What == TEXT("win")) { Result = 2; return; }
		if (What == TEXT("ready")) ClearActed();
		for (int32 I = 0; I < NU; ++I)
		{
			FUnit& W = U[I];
			if (W.Side != 2 || (W.Flags & 1)) continue;
			if (What == TEXT("level")) DevLevel(W, FMath::Min(W.Level + 5, W.Type == 0x1e || W.Type == 0x1f ? 99 : 40));
			if (What == TEXT("heal"))
			{
				W.HP = W.HPMax;
				W.MP = W.MPMax;
				FMemory::Memzero(W.Status, 6);
			}
			RecalcStats(I);
		}
		Touch();
	}
}
