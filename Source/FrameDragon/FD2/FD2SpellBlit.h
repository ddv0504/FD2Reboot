#pragma once

#include "CoreMinimal.h"
#include "FD2Types.h"
#include "FD2Game.h"

namespace FD2
{
	using FSpellSfxCallback = TFunction<void(int32 SoundId, int32 Channel)>;

	struct FSpellBlitState
	{
		FGame* Game = nullptr;     // the shaking and the sparks take from the random numbers of the game: the blows after a spell depend on it
		int32 Seed = 12345;
		bool bFixedSeed = false;

		struct FBlit00
		{
			int32 Frame[8] = { 0 };
		} S0;

		struct FBlit01
		{
			int32 Frame[8] = { 0 };
		} S1;

		struct FBlit03
		{
			int32 Frame[12] = { 0 };
			int32 BoltIdx[12] = { 0 };
			uint8 NextBolt = 0;
			uint8 bEnding = 0;
			uint8 SubTick = 0;
		} S3;

		TArray<uint8> FxDur;
		struct FBlit02
		{
			int32 Frame = 0;
			int32 Tick = 0;
		} S2;

		struct FBolts
		{
			int32 Frame[6] = { 0 };
			int32 Slot[6] = { 0 };
			int32 Shape[6] = { 0 };
			int32 Next = 0;
			bool bEnding = false;
		} S4, S5;

		struct FBlit06
		{
			int32 X[5] = { 0 };
			int32 Y[5] = { 0 };
			int32 Orb[5] = { 0 };
			int32 Spark[5] = { 0 };
			int32 Radius = 0;
			bool bSpread = false;
		} S6;

		struct FBlit07
		{
			int32 Frame[3] = { 0 };
			int32 Slot[3] = { 0 };
			int32 Next = 0;
			bool bEnding = false;
			int32 SubTick = 0;
		} S7;

		struct FBlit08
		{
			int32 Frame[16] = { 0 };
		} S8;

		struct FBlit09
		{
			int32 Count = 1;
			bool bOdd = false;
		} S9;

		int32 Rand()
		{
			if (bFixedSeed)
			{
				Seed = (int32)((uint32)Seed * 1103515245u + 12345u);
				return (Seed >> 16) & 0x7fff;
			}
			return Game->Rand();
		}
	};

	// Spell blit function signature. Modes 1, 4, 7 draw behind the figures and 2, 5, 8 in front of them (gathering, target, fading).
	// Returns:
	// - Mode 0: Phase 1 tick count
	// - Mode 3: Phase 2 tick count
	// - Mode 5: Hit signal (1 if hit lands on this tick, 0 otherwise)
	// - Mode 6: Phase 3 tick count
	typedef int32 (*FSpellBlitFunc)(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	extern const FSpellBlitFunc SpellBlitTable[10];

	int32 SpellBlit00_FireBolt(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit01_FierceFire(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit02_FireDragon(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit03_HeavenlyFire(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit04_LightningStrike(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit05_FallingThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit06_RoaringThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit07_DivineThunder(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit08_HolyLight(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);

	int32 SpellBlit09_Death(const FData& Data, FSpellBlitState& State, int32 CasterUnit, bool bCasterEnemy, int32 FxEntry, FBattleUI& UI, int32 Mode, const FSpellSfxCallback& Sfx);
}
