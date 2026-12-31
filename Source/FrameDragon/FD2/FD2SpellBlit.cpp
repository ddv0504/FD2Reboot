#include "FD2SpellBlit.h"

namespace FD2
{
	// One effect frame at its own position + (X, Y); the mode says which side of the figures it is on.
	static void Put(FBattleUI& UI, int32 FxEntry, int32 Frame, int32 X, int32 Y, int32 Mode)
	{
		if (UI.NumFx < UE_ARRAY_COUNT(UI.Fx)) UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, Frame, X, Y, Mode == 1 || Mode == 4 || Mode == 7 };
	}

	int32 SpellBlit00_FireBolt(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		const int32 TargetXOff = bCasterEnemy ? 0x94 : 0;

		switch (Mode)
		{
		case 0:
			return 0;

		case 1:
		case 2:
			// Mode 1 & 2: Caster prepare phase over/under blit
			return 0;

		case 3:
			for (int32 I = 0; I < 8; ++I)
			{
				State.S0.Frame[I] = I * -2;
			}
			return 0x1c;

		case 4:
			for (int32 I = 0; I < 7; ++I)
			{
				const int32 F = State.S0.Frame[I];
				if (F == 3 && Sfx)
				{
					Sfx(1, 0);
				}
				const uint8 bUnder = Data.Exe.U8(0x4424ee + I);
				if (F >= 0 && F < 16 && bUnder == 1)
				{
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x4424f5 + I * 4) + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x442511 + I * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F, BaseX, BaseY, true };
					}
				}
			}
			return 0;

		case 5:
		{
			int32 HitSignal = 0;
			for (int32 I = 0; I < 7; ++I)
			{
				const int32 F = State.S0.Frame[I];
				const uint8 bUnder = Data.Exe.U8(0x4424ee + I);
				if (F >= 0 && F < 16 && bUnder == 0)
				{
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x4424f5 + I * 4) + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x442511 + I * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F, BaseX, BaseY, false };
					}
				}
				State.S0.Frame[I]++;
				if (State.S0.Frame[I] == 9)
				{
					HitSignal = 1;
				}
			}
			return HitSignal;
		}

		case 6:
			return 0;

		case 7:
		case 8:
		default:
			return 0;
		}
	}

	int32 SpellBlit01_FierceFire(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		const int32 TargetXOff = bCasterEnemy ? 0x94 : 0;

		switch (Mode)
		{
		case 0:
			// Mode 0: Phase 1 initialize. No caster prepare phase.
			return 0;

		case 1:
		case 2:
			return 0;

		case 3:
			for (int32 I = 0; I < 8; ++I)
			{
				State.S1.Frame[I] = I * -2;
			}
			return 0x1f;

		case 4:
			for (int32 I = 0; I < 4; ++I)
			{
				const int32 F = State.S1.Frame[I];
				if (F >= 0 && F < 15)
				{
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x44252d + I * 4) + 0x50 + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x44254d + I * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F, BaseX, BaseY, true };
					}
				}
			}
			// Instances 4..7: frame + 15 at mirrored coordinates (idx = (I + 4) % 8 = I - 4)
			for (int32 I = 4; I < 8; ++I)
			{
				const int32 F = State.S1.Frame[I];
				if (F >= 0 && F < 15)
				{
					const int32 MirrorIdx = (I + 4) % 8;
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x44252d + MirrorIdx * 4) + 0x50 + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x44254d + MirrorIdx * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F + 15, BaseX, BaseY, true };
					}
				}
			}
			return 0;

		case 5:
		{
			int32 HitSignal = 0;
			// Instances 0..3: frame + 15 at mirrored coordinates (idx = (I + 4) % 8 = I + 4)
			for (int32 I = 0; I < 4; ++I)
			{
				const int32 F = State.S1.Frame[I];
				if (F >= 0 && F < 15)
				{
					const int32 MirrorIdx = (I + 4) % 8;
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x44252d + MirrorIdx * 4) + 0x50 + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x44254d + MirrorIdx * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F + 15, BaseX, BaseY, false };
					}
				}
			}
			// Instances 4..7: normal frame
			for (int32 I = 4; I < 8; ++I)
			{
				const int32 F = State.S1.Frame[I];
				if (F >= 0 && F < 15)
				{
					if (UI.NumFx < 32)
					{
						const int32 BaseX = Data.Exe.S32(0x44252d + I * 4) + 0x50 + TargetXOff;
						const int32 BaseY = Data.Exe.S32(0x44254d + I * 4);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, F, BaseX, BaseY, false };
					}
				}
			}
			for (int32 I = 0; I < 8; ++I)
			{
				State.S1.Frame[I]++;
				if (State.S1.Frame[I] == 9)
				{
					HitSignal = 1;
				}
				if (State.S1.Frame[I] == 5 && Sfx)
				{
					Sfx(1, 0);
				}
			}
			return HitSignal;
		}

		case 6:
			// Mode 6: End phase.
			return 0;

		case 7:
		case 8:
		default:
			return 0;
		}
	}

	int32 SpellBlit02_FireDragon(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		auto& S = State.S2;
		auto Step = [&]()
		{
			Put(UI, FxEntry, S.Frame, 0, 0, Mode);
			if (++S.Tick == (State.FxDur.IsValidIndex(S.Frame) ? State.FxDur[S.Frame] : 1))
			{
				S.Tick = 0;
				++S.Frame;
			}
		};
		switch (Mode)
		{
		case 0:
			S = FSpellBlitState::FBlit02();
			return 29;
		case 3:
			S.Frame = 16;
			return 12;
		case 6:
			Sfx(3, 0);
			S.Frame = 10;
			return 10;

		// the falling fire: behind the figures for a player caster, in front for an enemy
		case 1:
		case 7:
			if (!bCasterEnemy)
			{
				if (S.Frame == 10 && Mode == 1) S.Frame = 15;
				Step();
			}
			return 0;
		case 2:
		case 8:
			if (S.Frame == 7) Sfx(1, 0);
			if (bCasterEnemy)
			{
				if (S.Frame == 10 && Mode == 2) S.Frame = 15;
				Step();
			}
			if (S.Frame == 16) Put(UI, FxEntry, 16, 0, 0, Mode);
			return 0;

		// the target burning: frame 15 below, 16 and 17 in turn on top
		case 4:
			if (!bCasterEnemy) Put(UI, FxEntry, 15, 1, -1, Mode);
			return 0;
		case 5:
			if (bCasterEnemy) Put(UI, FxEntry, 15, -1, -1, Mode);
			Put(UI, FxEntry, S.Frame, 1, -1, Mode);
			if (++S.Frame == 17)
			{
				Sfx(2, 0);
				return 1;
			}
			if (S.Frame == 18) S.Frame = 16;
			return 0;
		default:
			return 0;
		}
	}

	int32 SpellBlit03_HeavenlyFire(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		const int32 TargetXOff = bCasterEnemy ? 0x14 : 0;

		switch (Mode)
		{
		case 0:
			for (int32 I = 0; I < 12; ++I)
			{
				State.S3.Frame[I] = I * -2;
				State.S3.BoltIdx[I] = I;
			}
			State.S3.NextBolt = 12;
			State.S3.bEnding = 0;
			State.S3.SubTick = 0;
			return 2;

		case 1:
			return 0;

		case 3:
			return 0x28;

		case 6:
			State.S3.bEnding = 1;
			return 0x14;

		case 4:
			// Blit03 renders lightning bolts only in Over-layer (Mode 2, 5, 8).
			return 0;

		case 2:
		case 5:
		case 8:
		{
			State.S3.SubTick = (State.S3.SubTick + 1) % 2;
			int32 HitSignal = 0;

			for (int32 I = 0; I < 12; ++I)
			{
				const int32 F = State.S3.Frame[I];
				const int32 Bolt = State.S3.BoltIdx[I];
				if (F >= 0 && F < 11)
				{
					if (UI.NumFx < 32)
					{
						const int32 BaseFrame = (int32)Data.Exe.U8(0x4425a9 + Bolt);
						const int32 BaseX = Data.Exe.S32(0x44256d + Bolt * 4) + TargetXOff;
						const int32 BaseY = -(int32)Data.Exe.U8(0x44259d + Bolt);
						UI.Fx[UI.NumFx++] = FBattleFx{ FxEntry, BaseFrame + F, BaseX, BaseY, false };
					}
				}

				if (State.S3.SubTick == 0)
				{
					const uint8 BaseFrame = Data.Exe.U8(0x4425a9 + Bolt);
					if (State.S3.Frame[I] == 0 && BaseFrame != 0 && Sfx)
					{
						Sfx(2, 0);
					}
					State.S3.Frame[I]++;
					if (State.S3.Frame[I] == 3)
					{
						if (BaseFrame == 0 && Sfx)
						{
							Sfx(1, 1);
						}
						HitSignal = 1;
					}
					if (State.S3.Frame[I] == 11 && State.S3.bEnding == 0)
					{
						State.S3.NextBolt = (State.S3.NextBolt + 1) % 12;
						State.S3.BoltIdx[I] = State.S3.NextBolt;
						State.S3.Frame[I] = 0;
					}
				}
			}
			return HitSignal;
		}

		default:
			return 0;
		}
	}

	// Shared by 電擊術 and 落雷術 (blit04 and blit05 differ only in these numbers and in their sounds).
	struct FBoltSpec
	{
		uint32 XTable;       // ten x positions
		int32 NumFrames;     // frames of one bolt shape (there are two shapes)
		int32 HitAt;         // frame counter values: damage lands, bolt jumps to the next position
		int32 JumpAt;
		int32 GatherTicks;
	};

	static int32 Bolts(const FBoltSpec& B, FSpellBlitState::FBolts& S, const FData& Data, FSpellBlitState& State, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode,
		TFunctionRef<void(int32 Bolt)> Strike)
	{
		switch (Mode)
		{
		case 0:
			for (int32 I = 0; I < 6; ++I)
			{
				S.Frame[I] = I * -2;
				S.Slot[I] = I;
				S.Shape[I] = State.Rand() % 2 * B.NumFrames;
			}
			S.Next = 6;
			S.bEnding = false;
			return B.GatherTicks;
		case 3:
			return 12;
		case 6:
			S.bEnding = true;
			return 8;
		case 2:
		case 5:
		case 8:
		{
			int32 Hit = 0;
			for (int32 I = 0; I < 6; ++I)
			{
				if (S.Frame[I] >= 0 && S.Frame[I] < B.NumFrames)
				{
					Put(UI, FxEntry, S.Shape[I] + S.Frame[I], Data.Exe.S32(B.XTable + S.Slot[I] * 4) + (bCasterEnemy ? 0x8f : 0), 0, Mode);
				}
				if (S.Frame[I] == 0) Strike(I);
				++S.Frame[I];
				if (S.Frame[I] == B.HitAt) Hit = 1;
				if (S.Frame[I] == B.JumpAt && !S.bEnding)
				{
					S.Next = (S.Next + 1) % 10;
					S.Slot[I] = S.Next;
					S.Frame[I] = 0;
					S.Shape[I] = State.Rand() % 2 * B.NumFrames;
				}
			}
			return Hit;
		}
		default:
			return 0;
		}
	}

	int32 SpellBlit04_LightningStrike(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		return Bolts({ 0x4425b5, 7, 3, 8, 2 }, State.S4, Data, State, bCasterEnemy, FxEntry, UI, Mode, [&](int32) { Sfx(1, 0); });
	}

	int32 SpellBlit05_FallingThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		return Bolts({ 0x4425dd, 6, 2, 7, 1 }, State.S5, Data, State, bCasterEnemy, FxEntry, UI, Mode, [&](int32 I)
		{
			if (I == 0) Sfx(1, 0);
			else if (I == 3) Sfx(1, 1);
		});
	}

	int32 SpellBlit06_RoaringThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		auto& S = State.S6;
		const bool bUnder = Mode == 1 || Mode == 4 || Mode == 7;
		// a player's orbs 0 and 1 pass behind the figures and the others in front; an enemy's are all in front
		auto Mine = [&](int32 I) { return bCasterEnemy ? !bUnder : bUnder == (I < 2); };
		switch (Mode)
		{
		case 0:
			Sfx(2, 0);
			S.Radius = 0;
			S.bSpread = false;
			return 7;
		case 3:
			if (!S.bSpread)
			{
				for (int32 I = 0; I < 5; ++I)
				{
					S.Orb[I] = -I;
					S.Spark[I] = 0;
				}
				Swap(S.X[2], S.X[4]);
				S.Y[2] = S.Y[4];
				S.Y[4] = S.Radius;
				S.bSpread = true;
			}
			return 12;
		case 6:
			Sfx(3, 0);
			S.Radius = 42;
			return 7;

		// the ring growing (2) and closing (8)
		case 1:
		case 2:
		case 7:
		case 8:
			for (int32 I = 0; I < 5; ++I)
			{
				const double Angle = (float)(I * 72) * 0.017453277f;
				S.X[I] = (int32)(FMath::Cos(Angle) * S.Radius + (bCasterEnemy ? 90 : 30));
				S.Y[I] = (int32)(FMath::Sin(Angle) * S.Radius * 1.2 + 30);
				if (Mine(I)) Put(UI, FxEntry, 4, S.X[I], S.Y[I], Mode);
			}
			if (Mode == 2) S.Radius += 6;
			else if (Mode == 8) S.Radius -= 6;
			return 0;

		case 4:
		case 5:
		{
			for (int32 I = 0; I < 5; ++I)
			{
				const int32 F = S.Orb[I] < 0 ? 4 : S.Orb[I];
				if (F == 1) S.Spark[I] = 5;
				if (!Mine(I)) continue;
				const int32 FX = Data.Exe.S32(0x442605 + F * 4), FY = Data.Exe.U8(0x442619 + F);
				const bool bMirror = bCasterEnemy && F < 3;
				Put(UI, FxEntry, F, S.X[I] + (bMirror ? -FX : FX), S.Y[I] + (bMirror ? 0 : FY), Mode);
			}
			if (Mode == 4) return 0;
			int32 Hit = 0;
			for (int32 I = 0; I < 5; ++I)
			{
				if (S.Spark[I] != 0)
				{
					Put(UI, FxEntry, S.Spark[I], S.X[I] - 60, S.Y[I] - 20, Mode);
					if (++S.Spark[I] == 10) S.Spark[I] = 0;
				}
				if (S.Orb[I] == 0) Sfx(1, I == 0 || I == 2 ? 0 : 1);
				if (++S.Orb[I] == 5) S.Orb[I] = 0;
				if (S.Orb[I] == 2) Hit = 1;
			}
			return Hit;
		}
		default:
			return 0;
		}
	}

	int32 SpellBlit07_DivineThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		auto& S = State.S7;
		switch (Mode)
		{
		case 0:
			for (int32 I = 0; I < 3; ++I)
			{
				S.Frame[I] = I * -3;
				S.Slot[I] = I;
			}
			S.Next = 4;
			S.bEnding = false;
			S.SubTick = 0;
			return 2;
		case 3:
			return 32;
		case 6:
			S.bEnding = true;
			return 16;
		case 2:
		case 5:
		case 8:
		{
			int32 Hit = 0;
			S.SubTick ^= 1;
			for (int32 I = 0; I < 3; ++I)
			{
				if (S.Frame[I] >= 0 && S.Frame[I] < 5)
				{
					Put(UI, FxEntry, S.Frame[I], Data.Exe.S32(0x44261e + S.Slot[I] * 4) + (bCasterEnemy ? 0x82 : 0), 0, Mode);
				}
				if (S.SubTick != 0) continue;   // every frame is shown for two ticks
				if (S.Frame[I] == 1 && I < 2) Sfx(1, I);
				++S.Frame[I];
				if (S.Frame[I] == 2) Hit = 1;
				if (S.Frame[I] == 7 && !S.bEnding)
				{
					S.Next = (S.Next + 1) % 10;
					S.Slot[I] = S.Next;
					S.Frame[I] = 0;
				}
			}
			return Hit;
		}
		default:
			return 0;
		}
	}

	int32 SpellBlit08_HolyLight(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		auto& S = State.S8;
		switch (Mode)
		{
		case 0:
			for (int32 I = 0; I < 16; ++I) S.Frame[I] = I * -2;
			return 3;
		case 3:
			return 34;
		case 6:
			return 2;
		case 2:
		case 5:
		{
			int32 Hit = 0;
			for (int32 I = 0; I < 16; ++I)
			{
				if (S.Frame[I] >= 0 && S.Frame[I] < 8) Put(UI, FxEntry, S.Frame[I] + Data.Exe.U8(0x442646 + I), 0, 0, Mode);
				if (S.Frame[I] == 0) Sfx(1, 0);
				if (S.Frame[I] == 4) Sfx(2, 1);
				if (++S.Frame[I] == 4) Hit = 1;
			}
			return Hit;
		}
		default:
			return 0;
		}
	}

	int32 SpellBlit09_Death(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx)
	{
		auto& S = State.S9;
		switch (Mode)
		{
		case 0:
			S = FSpellBlitState::FBlit09();
			return 20;
		case 3:
			return 60;
		case 6:
			return 20;

		// frame 0 flickers in and out before and after the quake and stays during it
		case 1:
		case 7:
			if (!S.bOdd) Put(UI, FxEntry, 0, 0, 0, Mode);
			S.bOdd = !S.bOdd;
			return 0;
		case 4:
			Put(UI, FxEntry, 0, 0, 0, Mode);
			return 0;
		case 5:
			Put(UI, FxEntry, S.Count / 2, 0, 0, Mode);
			if (S.Count == 6) Sfx(1, 0);
			else if (S.Count == 0x24) Sfx(2, 1);
			++S.Count;
			return S.Count > 0x10 && S.Count < 0x2c ? 1 : 0;
		default:
			return 0;
		}
	}

	const FSpellBlitFunc SpellBlitTable[10] =
	{
		SpellBlit00_FireBolt,
		SpellBlit01_FierceFire,
		SpellBlit02_FireDragon,
		SpellBlit03_HeavenlyFire,
		SpellBlit04_LightningStrike,
		SpellBlit05_FallingThunder,
		SpellBlit06_RoaringThunder,
		SpellBlit07_DivineThunder,
		SpellBlit08_HolyLight,
		SpellBlit09_Death,
	};
}
