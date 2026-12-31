// FD2 game logic, ported from the original FD2.EXE (Watcom C, DOS/4GW).
// Each method notes the original function address it was ported from.
// The logic runs on its own thread (see FD2Host) and blocks in Host->Yield()
// wherever the original waited for the timer or the keyboard; the presentation
// layer reads this object only while the logic thread is blocked.
#pragma once

#include "CoreMinimal.h"
#include "FD2Types.h"
#include "FD2Data.h"
#include "FD2Ui.h"

namespace FD2
{
	inline constexpr double TickTime = 1 / 18.2065;   // timer tick of the original in seconds

	class IHost
	{
	public:
		virtual ~IHost() {}
		// Block the logic thread for Seconds (scaled by the host's speed setting).
		virtual void Wait(double Seconds) = 0;
		// Block until at least one key is queued.
		virtual void WaitForKey() = 0;
		// Original INT16h AH=1: is a key waiting?
		virtual bool KeyHit() = 0;
		// Original INT16h AH=10h: scan<<8 | ascii (blocks).
		virtual uint16 ReadKey() = 0;
		virtual void FlushKeys() = 0;
		// Monotonic time in seconds (unscaled).
		virtual double Now() = 0;
		// FDMUS.DAT song Id (-1 = fade out), AIL loop count (0 = forever)
		virtual void OnMusic(int32 Id, int32 Loops) = 0;
		// the song that plays fades to nothing or back
		virtual void OnMusicSwitch(bool bOn) {}
		// sample Id of the FDOTHER sound bank Entry on sample handle Channel (0/1), Loops times
		virtual void OnSfx(int32 Entry, int32 Id, int32 Channel, int32 Loops = 1) = 0;
		virtual bool ReadSave(TArray<uint8>& Out) = 0;
		virtual bool WriteSave(const TArray<uint8>& In) = 0;
		virtual void SetLanguage(ELang L) = 0;
		// marks a poll loop that is only waiting for player input (automation "idle")
		virtual void SetAwaitingInput(bool bOn) = 0;
		virtual bool SkipIntro() { return false; }
		virtual void Screenshot(const FString& Name) {}
		// automation-only test hooks ("debug ..." script lines), run on the logic thread
		virtual bool PollDebug(FString& Out) { return false; }
	};

	// -------------------------------------------------------------- presentation state
	enum class EPanel : uint8
	{
		None, Title, Battle, Cinema,
		Black   // nothing but UI.Layers on a black screen (game over, ending)
	};

	// Full-screen pictures and ANI.DAT cut-scenes (opening, title, ending).
	struct FCinemaUI
	{
		int32 Afm = -1, Frame = 0, Pal = 0;   // ANI.DAT entry, frame, starting palette (FDOTHER entry)
		int32 Picture = -1, PicPal = 0;       // FDOTHER picture drawn at (0,0)
		int32 ScrollRow = -1;                 // opening prologue: top row of FDOTHER[0x45..0x49] (147 rows each)
		bool bLightning = false;              // in palette 0x66, which shows what is black in 0x65
		bool bSkipHint = false;               // remake: "any key skips" hint while the opening plays
	};

	// What the logic waits for when it asks for a key (one of the original's waiting loops each).
	enum class EWait : uint8 { None, Map, Range, Target, Talk, Menu, YesNo, Overview, Minimap, Title, Slots, Town, Shop, Roster };

	// One figure of the side-view battle screen: a FIGANI animation frame.
	struct FBattleFig
	{
		int32 Entry = -1;         // FIGANI entry (type * 3 + k)
		int32 Frame = 0;
		int32 DX = 0, DY = 0;     // offset from the frame's own screen position (shake / slide)
		bool bSolid = false;      // silhouette in colour 0x21 (the tick a blow lands)
		int32 Flash = 0;          // struck by a spell: drawn in one palette ramp, shade shift << 8 | first colour (0x20 fire, 0xb0 lightning)
	};

	struct FBattleFx
	{
		int32 Entry = -1;         // FDOTHER effect animation entry
		int32 Frame = 0;
		int32 X = 0, Y = 0;       // screen offset added to effect's frame position
		bool bUnder = false;      // drawn behind both figures instead of in front of them
	};

	struct FBattleUI
	{
		int32 Attacker = -1;
		int32 Defender = -1;
		int32 Strike = 0;
		bool bScene = false;
		int32 SceneDX = 0;        // whole scene shift while the camera changes sides
		int32 SceneDY = 0;        // background/panel vertical shift (1-line shake: magic 3, 7, 9; figures/effects remain stationary)
		int32 Bg = -1;            // BG.DAT entry drawn at (0, 50)
		int32 BgLut = -1;         // FDOTHER[3] colour table over backdrop and platform while a spell is cast
		int32 Platform = -1;      // TAI.DAT entry drawn at (164 + PlatformDX, 157)
		int32 PlatformDX = 0;
		int32 Streak = -1;        // BG.DAT 0..2 speed lines drawn at (StreakDX, 50)
		int32 StreakDX = 0;
		FBattleFig Figs[3];
		int32 NumFigs = 0;
		FBattleFx Fx[32];
		int32 NumFx = 0;
		int32 PanelLow = -1;      // unit whose status panel is at (0, 154)
		int32 PanelHigh = -1;     // unit whose status panel is at (171, 4)
		FLinearColor Back = FLinearColor::Black;   // palette colour 0 (flashes on criticals)
		int32 Pal = 0;            // FDOTHER palette of the whole screen (0x39 behind the names of the staff)
	};

	struct FMapNumber
	{
		uint8 Unit, Slot, X, Glyph;   // digit FDOTHER[5][Glyph] in one of the four places over a unit
	};

	struct FMapHpFrame
	{
		int32 Unit = -1;
		int32 DX = 0, DY = 0;         // from the tile of the unit
		int32 Width = 0;              // of the bar: 1 .. 70, 0 while the frame opens
	};

	struct FMapFxUI
	{
		int32 Layers = 2;             // 2 whole map, 1 without cursor and panel, 0 also without foreground tiles
		TArray<uint8> Targets;        // units that Picture and Paint are for
		int32 Bank = 6, Picture = -1; // FDOTHER picture on every target ...
		int32 Under = 0;              // ... over this many pictures before it
		int32 Lift = 6;               // ... this much higher than its tile
		bool bInstead = false;        // ... in its place, and everybody else faces down (lightning)
		int32 Paint = -1;             // targets once more, facing down, in one palette colour or ramp (FFD2Assets::IconPaint); -2 as they are
		bool bTurned = false;
		FMapHpFrame Hp[2];            // quick battle: HP of the unit that is attacked and of the one that strikes back
		int32 HpPicture = 0;          // FDOTHER[6] picture of these frames, 0x27 .. 0x30 while they open
		int32 Quake = -1;
		int32 ShakeY = 0;             // whole map this many pixels higher
		int32 Light = -1;             // FDOTHER[3] table 0 (bright) .. 9: round light on the ground
		int32 LightX = 0, LightY = 0, LightR = 0;   // its centre (map pixels) and height / 2
		int32 Beam = -1;              // >= 0: light falls from the top of the view, 0..5 fifths further down
		int32 Seal = -1, SealX = 0, SealY = 0;      // hexagram picture on the ground of a tile
		int32 CutUnit = -1, CutRows = 0;            // unit that comes (or goes) row by row
		bool bCutIn = false;
		int32 NewFrom = MAX_int32, NewLift = -1;    // units from this one on have just arrived: not seen yet (-1) or still this high up
		TArray<uint8> Hopping;        // units that stand 12 higher for a moment (story)
		TArray<FMapNumber> Numbers;
		int32 Hop = -1;
		FLinearColor Back = FLinearColor::Black;    // palette colour 0 (frame around the map)
	};

	// Banners between the phases of a turn: pictures of FDOTHER[5], in original pixels.
	struct FPhaseUI
	{
		int32 Picture = -1;           // 0x50 PLAYER or 0x52 ENEMY; PHASE (0x51) belongs to both
		int32 Slide = 0;              // still this far apart, coming from the left and from the right
		int32 Mosaic = 0;             // > 1: the map in squares of this size, and as much darker
		int32 Sign = -1, SignY = 0;   // 0x53 .. 0x5b: sign with the number of the turn
	};

	// Frame table of a FIGANI animation (what the logic needs for timing).
	struct FAnimInfo
	{
		int32 Count = 0;
		int32 Charge = 0;         // byte 1: the attacker crosses to the other side
		int32 Start = 0;          // byte 2: first frame shown on the defender's side
		int32 SfxBank = -1;
		TArray<uint8> Hit, Sfx, Dur, Flag;
	};

	struct FUIState
	{
		EPanel Main = EPanel::None;
		EWait Waiting = EWait::None;
		FUiLayer Panel;            // terrain panel, part of the map picture
		TArray<FUiLayer> Layers;   // boxes, menus and texts over the map; in town the whole picture
		struct FZoom { int32 X = 0x5000, Y = 0x3200, Step = 0x80; } Zoom;
		int32 Cursor = 1;          // shape of the cursor in the map picture (CursorMode), 0 none
		bool bSkipHint = false;    // remake: "Esc skips" hint in story talk
		FPhaseUI Phase;
		FBattleUI Battle;
		FMapFxUI MapFx;
		float Fade = 0.f;          // 0 visible .. 1 black, -1 white
		FLinearColor Flash = FLinearColor::Transparent;
		int32 MusicId = -1;
		TArray<FString> TitleMenu;
		int32 TitleSel = 0;        // -1: none is lit
		FCinemaUI Cinema;
		uint32 Revision = 0;       // bumped on every change the view should notice
	};

	struct FCell
	{
		uint16 Tile = 0;   // tile id (& 0x3ff)
		uint16 Index = 0;  // flags & 0x1f (event / chest index)
		uint8 Attr0 = 0;   // tile attribute flags (0x20 chest, 0x40 search spot, 0x80 overlay)
		uint8 Terrain = 0; // tile attribute byte 1 (terrain class, index of cost tables)
		uint8 Attr2 = 0;
		uint8 Attr3 = 0;
	};

	struct FQuit {}; // thrown through the logic thread on shutdown
	struct FReturnToTitle {}; // ending / quit back to the title screen

	class FGame
	{
	public:
		FGame(FData& InData, IHost& InHost);

		void Main();

		// --- state the presentation reads -----------------------------------
		FData& Data;
		IHost& Host;
		FUIState UI;

		FUnit BattleUnits[MaxUnits];
		FUnit RosterUnits[MaxRoster];
		FUnit* U = nullptr;
		int32 NU = 0;
		int32 NumRoster = 0;
		int32 NumPartySlots = 0;
		int32 NumEnemyRoster = 0;
		uint8 State[StateSize];
		bool bHaveState = false;
		TArray<uint8> Map;
		int32 MapEntry = -1;             // FDFIELD entry the map came from (remake: picks the replacement stage picture)
		int32 MapW = 0, MapH = 0;
		TArray<uint8> TileAttr;
		int32 TileSet = 0;               // FDSHAP tileset (graphics entry TileSet*2, attributes TileSet*2+1)
		TArray<uint8> Placements;
		uint8 Flags32[32];
		int32 Stage = 0;
		int32 TextBank = 1;
		int32 Turn = 0;
		int32 Gold = 0;
		int32 ScrollX = 0, ScrollY = 0;
		int32 CurX = 0, CurY = 0;
		int32 CurSX = 0, CurSY = 0;
		int32 ViewW = 13, ViewH = 8;
		int32 CursorMode = 1;
		int32 PendingEvent = 0xff;
		int32 Result = 0;
		int32 ExpGain = 0;
		int32 MenuSel = 0;
		int32 ActedFlag = 0;
		int32 TextArg1 = 0, TextArg2 = 0;
		int32 TextNum = 0;
		uint8 QuickBattle = 0;
		uint8 TerrainPanel = 1;
		uint8 PanelEnabled = 1;
		uint8 MusicOn = 1, SfxOn = 1;
		uint8 ExactSpawn = 0;
		uint8 FadeWalk = 0;
		int32 CycleUnit = 0;
		int32 F1Count = 3;
		int32 WarpX = 0, WarpY = 0;
		int32 FrameA = 0, FrameB = 0;
		int32 FrameTick = 0;
		int32 Toggle = 0, ToggleTick = 0;
		int32 RangePhase = 0, RangeTick = 0;   // colours of the marked cells
		int32 Trail = -1;                // byte in Map: the next cell of an item's lit line
		int32 BackStage = -1;
		int32 Wave = 15;
		int32 BackAt = 0, BackSpeed = 1;
		int32 Water = 0, WaterTick = 0;        // colours of the water (palette rotation)
		bool bWaterStill = false;
		int32 Shiver = 0, ShiverTick = 0;
		int32 PanelX = 1;
		int32 MenuPhase = 0, MenuTick = 0;     // blinking menu icon
		int32 MouthCount = 0, MouthStep = 0;
		int32 TextX = 0, TextY = 0, TextTop = 0;   // where the next letter goes, top of the lines in the box
		int32 Unread = 0;                // remake: rows written since the last key (long translations wait once more)
		int32 BoxLayer = 0, FaceLayer = -1;    // UI.Layers of the open box and of its face
		TArray<FUiLayer> Kept;
		uint8 StepCount = 0;
		double Clock = 0;                // ticks the game has waited so far
		// Between the pictures of its quick effects the original waits 0..10 ms, as drawing one took long enough. With this much per
		// picture the light pillar lasts as long as its sound (FDOTHER[0x50] sample 11, 1 s). FD2Trace sets 0, its original needs no time.
		double DrawTime = 0.027;
		int32 DuelBg = 0;
		int32 TestBg = 0;                // art checks: backdrop and platform of "debug battle type <N> <side> <M> <backdrop>"
		int32 WalkTick = 0;
		int32 WalkX = 0, WalkY = 0;      // pixels the walking unit has left its tile ...
		bool bWalkScroll = false;
		int32 LastMusic = 0xff;
		int32 FieldCursorPhase = -1;
		int32 AiMagicScore = 0, AiMagicX = 0, AiMagicY = 0, AiSpell = 0;
		int32 AiItemScore = 0, AiItemX = 0, AiItemY = 0, AiItemSlot = 0;
		int32 AiAtkX = 0, AiAtkY = 0, AiAtkTarget = 0, AiAtkScore = 0;
		// town
		int32 TownSpot = 0;
		const uint8* TownTable = nullptr;
		int32 TownStep = 0, FigStep = 0;
		int32 RoomLayer = -1;            // UI.Layers of the room that is entered; the next one is the purse
		int32 RoomBank = 0, Keeper = 0;
		int32 ListTop = 0, ListCount = 0;
		int32 BuySel = 0, BuyTop = 0;
		TArray<FUiItem> KeptRoom;        // the room, as Kept
		int32 PendingFocus = -1;         // speaker unit for the next dialogue box
		int32 LastFound = -1;
		uint16 Seed = 0;

		// --- helpers ---------------------------------------------------------
		FUnit& Un(int32 I) { return U[I]; }
		uint8* UB() { return reinterpret_cast<uint8*>(U); }
		uint8* Cell(int32 X, int32 Y) { return &Map[4 + (Y * MapW + X) * 4]; }
		FCell CellInfo(int32 X, int32 Y);
		int32 Rand();
		int32 Tick() const { return FMath::FloorToInt32(Clock + 1e-6); }        // BIOS timer 18.2Hz
		void Delay(int32 Ms);
		double ToTick(int32 N) const;                                          // seconds until the N-th clock tick from now
		void WaitTick(int32 N);
		void WaitTickOrKey(int32 N);
		// Remake (user 11/01 "intro 애니메이션 스킵 기능"): while bCineSkippable, every wait polls the keys, so one key ends
		// the whole opening at once (the original only polls between scroll rows, not in its cut scenes and pictures)
		void WaitSkippable(double Seconds);
		bool bCineSkippable = false, bCineSkipped = false;
		// Remake (user 12/28 "대사 스킵 기능 추가"): Esc in story talk (ShowText) skips the rest of its scene. The scene script
		// still runs to its end, only without text, waits and sounds, so the map is left exactly as after reading it all.
		bool bSkipTalk = false;
		bool bMaySkip = true;            // remake: Esc skips story talk, the arrows reach the secret shops; off when a recorded game of the original is played again
		bool KeyHit();
		uint8 WaitKey(EWait For, TFunctionRef<void()> Step);
		void FlushKeys();
		void Touch() { ++UI.Revision; }
		void Shade(float V) { UI.Fade = V; bWaterStill = true; }
		TArray<FUnit> Drawn;                                                   // the units as the last picture of the map showed them: who comes, goes or turns is seen with the next one
		void Look() { Drawn = TArray<FUnit>(U, NU); }
		void Music(int32 Id, int32 Mode = 0);
		void Sfx(int32 Bank, int32 Id, bool bSecond = false, int32 Loops = 1);
		void Redraw(int32 Mode = 0);
		void IdleStep();
		void AnimCounters();                                                   // the same and GroundStep
		void GroundStep(bool bUnits = true);
		void UnitStep();
		void WaterStep();
		void ResetPhases();                                                    // tests: everything at the first picture of its idle movement
		void FadeOut();
		void FadeIn();
		void PhaseBanner(int32 Picture, int32 Ms);
		void TurnSign();
		FString SysText(int32 Index) const { return ResolveTokensNoArgs(Data.PlainString(0, Index)); }
		static FString ResolveTokensNoArgs(const FString& S) { return S; }
		FString UnitName(const FUnit& Un) const { return SysText(Un.Id + 1); }
		FString ItemName(int32 Item) const { return SysText(Item + 0xb5); }
		FString SpellName(int32 Spell) const { return SysText(Spell + 0x1b9); }
		FString ClassName(int32 Class) const { return SysText(Class + 0x96); }
		FString RaceName(int32 Race) const { return SysText(Race + 0x8c); }

		// --- boxes, menus, texts (FD2Game_Ui.cpp) ----------------------------
		FUiLayer& Layer(bool bMap = false);                                    // a new one on top; bMap: only inside the map window
		void Picture();                                                        // one picture the original drew without waiting
		void MapFrame(bool bCursor, bool bPanel);
		void GroundPanel();
		void Face(int32 Picture);
		uint8 WaitTalk(bool bArrow);
		void Letter();
		void ScrollText();
		void NewLine();
		TArray<FString> Wrap(FString S, int32 Width, int32 MaxRows) const;     // a translation in rows, where it has breaks itself unless that is too many
		void Type(const FTextChunk& Ch);
		void Write(int32 Bank, int32 Index, int32 X = 0, int32 Y = 0);
		void TalkOpen(int32 Portrait, int32 Box, int32 Speaker);
		void TalkClose(bool bFar);
		void Say(int32 Index);
		void BoxIn();
		void PortraitOpen(int32 Type);
		void PortraitText(int32 Index, int32 Line);
		void PortraitClose();
		int32 YesNo();
		void YesNoClose();
		int32 CrossMenu(const int32* Labels, int32* Disabled, const int32* AtOpening = nullptr, bool bKeepSel = false);
		void UnitPanel(FUiLayer& L, const FUnit& W, int32 X, int32 Y) const;
		void StatusValues(const FUnit& W);
		void StatusBoxes(int32 I, bool bSpells);
		void StatusOpen(int32 I, bool bSpells);
		void StatusList(int32 I, bool bSpells, int32 Selected);
		void ItemValue(FUiLayer& L, const uint8* It, int32 X, int32 Y, bool bShop);   // attack, defence or what it heals
		void StatusSlide(bool bIn, bool bSound);
		void StatusClose(bool bSound);
		int32 StatusPick(int32 I, bool bSpells, int32 N);
		FString ResolveTokens(const FString& In) const;
		void SpeakerFor(int16 Code, int32 Arg, int32& OutPortrait, int32& OutBox, FString& OutSpeaker, int32& OutFocus);
		const TCHAR* T(EStr S) const { return Tr(S, Data.Language()); }

		// --- map / cursor ---------------------------------------------------
		void ClearOverlay();
		void RangeFill(const uint8* Cost, int32 X, int32 Y, int32 Mv);
		int32 FindPath(const uint8* Cost, int32 X, int32 Y, int32 Mv, uint8* Out, int32 TX, int32 TY, int32 Mode);
		void MarkBlockers(int32 Side);
		void ClearOverlayAtUnits(int32 Except, int32 Side);
		int32 CountNear(int32 X, int32 Y, int32 Dist, uint8* Out, int32 Side);
		int32 RangeTargets(int32 X, int32 Y, uint8* Out, int32 Range, int32 MinRange, int32 Side);
		int32 LineTargets(int32 X, int32 Y, uint8* Out, int32 FromX, int32 FromY, int32 Len, int32 Side);
		int32 CollectReachable(TArray<uint8>& Out);
		void CursorUp(); void CursorDown(); void CursorRight(); void CursorLeft();
		void CursorTo(int32 X, int32 Y);
		void CursorToUnit(int32 I) { CursorTo(Un(I).X, Un(I).Y); }
		void ScrollTo(int32 X, int32 Y);
		int32 UnitAtCursor();
		int32 FindUnitById(int32 Id);
		void ApplyOpenedChests();
		int32 FindChestTile(int32 Index, int32& OX, int32& OY);
		bool IsGone(int32 I) { return (Un(I).Flags & UF_Gone) != 0; }
		void Remove(int32 I) { Un(I).Flags = 1; }

		// --- units ----------------------------------------------------------
		void StepSound(int32 I);
		void StepUnit(int32 I, int32 Dir);
		void WalkDirs(int32 I, const uint8* Dirs, int32 N);
		void ResetFacing();
		void MarkActed(int32 I) { Un(I).Flags |= UF_Acted; }
		void ClearActed();
		void CheckAllActed();
		void WalkScript(int32 Index);
		void CheckEventTile(int32 X, int32 Y, int32 Phase);
		void FaceTowards(int32 A, int32 B);
		bool IsFlying(int32 I);
		int32 MoveClass(int32 I);                                              // class used for terrain costs
		uint8 SlotItem(int32 I, int32 S) { return Un(I).Slot[S].Item; }
		void RecalcStats(int32 I);
		void RecalcRoster(int32 R);
		int32 FindEquipped(int32 I, int32 Armor);
		int32 CountItems(int32 I);
		void RemoveItem(int32 I, int32 S);
		int32 AddItem(int32 I, int32 Item);
		void EquipSlot(int32 I, int32 S);
		bool CanEquip(int32 I, int32 Item);
		void GiveToAnyPlayer(int32 Item);
		int32 SpellList(int32 I, uint8* Out);
		void LearnSpell(int32 I, int32 Spell);
		int32 FindItemSlot(int32 I, int32 Item);
		int32 CountSide(int32 Side);
		bool RosterHas(int32 Id);
		int32 AnyoneHasItem(int32 Item);
		void SetAI(int32 From, int32 To, int32 Mode);
		void KillFrom(int32 From);
		void HealRosterFull();

		// --- stage setup / roster -------------------------------------------
		void LoadStageFiles(int32 S);
		void InitStage(int32 S);
		void SpawnGroup(int32 Group);
		void CreateEnemy(int32 R);
		void JoinParty(int32 Type);
		void SyncRoster();
		void StartStage();
		void SetupScene(const uint8* Xs, const uint8* Ys, const uint8* Dirs, int32 DirConst, int32 From, int32 To,
			int32 Extra, int32 EX, int32 EY, int32 EDir, int32 SX, int32 SY);

		// --- turn flow ------------------------------------------------------
		int32 PlayerInputStep();
		int32 TargetSelect(int32 Mode, int32 N, const uint8* List, int32 PanelUnit = -1);
		int32 PlayerUnitTurn(int32 I);
		int32 CommandMenu(int32 I, int32* Disabled, int32 bMoved);
		void EndPlayerPhase();
		void RestPlayers();                                                    // its beginning: who did nothing recovers
		void TimedEvents(int32 Phase);
		void PhaseStatus(int32 Side);
		void AllyPhase();
		void EnemyPhase();
		void RunVictoryCheck(int32 I);                                         // stgA[stage]
		void RunEvent(int32 Id, int32 I);                                      // evtB[id]

		// --- combat ---------------------------------------------------------
		struct FHit { int32 Miss = 1; int32 Crit = 0; int32 Poison = 0; int32 Double = 0; int32 Dmg = 0; };
		int32 AttackOnce(int32 A, int32 D, bool& bMiss);
		void AttackCalc(int32 A, int32 D, FHit& Out);
		int32 CanCounter(int32 A, int32 D);
		int32 CanCounterAI(int32 D, int32 X, int32 Y);
		int32 QuickStrikes(int32 A, int32 D, FMapHpFrame& Bar);
		void Battle(int32 A, int32 D);
		void AnimatedBattle(int32 A, int32 D);
		int32 AnimatedStrikes(int32 A, int32 D);
		bool AnimInfo(int32 Entry, FAnimInfo& Out, bool bFx = false) const;
		void SceneOpen(int32 A, int32 D, int32 Bg);                            // empty scene with the panel of A
		void SceneClose();                                                     // back to the map
		void SceneIntro(int32 A, int32 AtkFig, int32 DefFig, bool bAlone, int32 Platform);
		void SceneCast(int32 C, int32 S, int32 Fig, const FAnimInfo& An, int32 Target);
		void SceneAttackAlone(int32 I, int32 FirstFrame);
		void SceneSpell(int32 C, int32 S, int32 N, const uint8* T, bool bSpend);
		int32 TargetsBg(int32 N, const uint8* T);
		int32 BattleBgOf(int32 I, bool bPlatform);
		void ScenePanel(int32 I);
		void SceneChangeSides(int32 Shown, int32 ShownFig, int32 NewBg, int32 NewPlatform, bool bLeftward);
		void DeathCheck();
		void GainExp(int32 I);
		int32 GrowthRoll(int16* Stat, const uint8* G, int32 Msg, int32 Line);
		int32 CollectDrops(uint8* Out, int32 OnlyEvents);
		void GiveDrops(int32 I, int32 N, const uint8* List);
		void ChestOrSearch(int32 I);
		bool RestHealAI(int32 I);

		// --- magic & items --------------------------------------------------
		int32 MagicDamage(int32 T, int32 Spell);
		int32 ApplyDamage(int32 T, int32 Dmg);
		int32 HealHP(int32 T, int32 Amt);
		int32 HealMP(int32 T, int32 Amt);
		void SpendMP(int32 C, int32 Spell);
		void CastSpell(int32 C, int32 Spell, int32 N, uint8* T, bool bPlayer);
		void MapSpell(int32 C, int32 Spell, int32 N, const uint8* T);
		void SpellDamageAll(int32 C, int32 Spell, int32 N, const uint8* T, bool bSpend, bool bLightning);
		void SpellHealAll(int32 C, int32 Spell, int32 N, const uint8* T, int32 Power, bool bSpend);
		void SpellBuff(int32 N, const uint8* T, int32 Which);
		void SpellCure(int32 N, const uint8* T, int32 Offset);
		void SpellInflict(int32 N, const uint8* T, int32 Offset);
		void SpellRestore(int32 N, const uint8* T);                            // fnC25
		void SpellWarp(int32 C, int32 N, const uint8* T);
		void SpecialAttack(int32 C, int32 Spell, int32 N, const uint8* T);
		void GreatMagic(int32 C, int32 Spell);
		FLinearColor SpellGlow(int32 Spell);                                   // palette colour 0 while a spell is cast
		void Teleport(int32 I, int32 X, int32 Y, int32 FromX, int32 FromY);
		void UseItem(int32 I, int32 Slot, int32 N, uint8* T);
		// their pictures (UI.MapFx)
		void FxShow(double Seconds);                                           // one picture of an effect
		void FxEffect(int32 Spell, int32 N, const uint8* T);
		void FxBlink(int32 N, const uint8* T);
		void FxRest(const TArray<uint8>& T, double Seconds);                   // units that recover by resting
		void FxHpFrame(int32 I, FMapHpFrame& Out) const;
		void FxBlow(const uint8* Weapon, int32 D, bool bMiss);
		void FxFlash(FColor C);                                                // whole screen, twice
		void FxRamp(int32 Spell, int32 N, const uint8* T);
		void FxLightning(int32 N, const uint8* T);
		void FxBorder(int32 Spell);
		void FxCircle(int32 I, int32 R, int32 DR);
		void FxPillar(int32 X, int32 Y, int32 R, int32 DR, bool bFade);
		void FxQuake();
		bool FxSeen(int32 I) const;
		void FxNumber(int32 I, int32 V, int32 Zero);
		void FxMiss(int32 I);
		TArray<FMapNumber> Digits;                                             // what FxNumbers is going to show
		void FxNumbers();
		int32 MagicMenu(int32 I);
		int32 ItemMenu(int32 I);
		bool PickItem(int32 I, bool bUsableOnly);
		void EquipMenu(int32 I);
		void ViewStatus(int32 I);

		// --- AI ---------------------------------------------------------------
		void AITurn(int32 I, int32 Side);
		bool AIApproachNearest(int32 I, int32 Side);
		bool AIApproachAny(int32 I, int32 Side);
		int32 AIEvalAttack(int32 I, int32 Side);
		bool MoveToward(int32 X, int32 Y, int32 I, int32 Side);
		int32 AIDecide(int32 I, int32 Side);
		int32 AIUseItem(int32 I, int32 Side);
		int32 AICastMagic(int32 I, int32 Side);
		int32 AIAttack(int32 I, int32 Side);
		int32 AIEvalItems(int32 I, int32 Side);
		int32 AIItemScore(int32 Item, int32 N, const uint8* T);
		int32 AIEvalMagic(int32 I, int32 Side);
		int32 AIMagicScore(int32 Spell, int32 N, const uint8* T);

		// --- menus / system -------------------------------------------------
		int32 FieldMenu();
		void SettingsMenu();
		int32 SystemMenu();
		void Overview();
		void Heading(FUiLayer& L, EStr Id, int32 Mid, int32 Y, int32 W, uint8 Back);
		void Minimap();
		bool SaveBattle();
		static bool HasBattle(const TArray<uint8>& B) { return B[0x30c5] < 30 && B[0x30c4] <= MaxUnits; }   // or this file only has chapters
		bool LoadBattle();
		bool ReadSaveFile(TArray<uint8>& Buf);
		bool WriteSaveFile(TArray<uint8>& Buf);
		static void Crypt(uint8* P, int32 N);
		static int32 Checksum(const uint8* P, int32 N);

		// --- title / town / roster -----------------------------------------
		int32 Title();
		int32 TitleFlow();
		bool HasTown(int32 S) const { return Data.Exe.U8(0x4423e7 + S) == 0; } // after the stage before S
		bool Ask(int32 Index, int32 X = 95);                                   // yes or no, asked by the messenger
		int32 InterStage();
		void TownPicture();
		void TownZoom(int32 I);
		int32 TownEnter();
		int32 SaveSlotPick(const TArray<uint8>& Buf, bool bTalk);
		void OpenSave(TArray<uint8>& Buf);                                     // the save file, or an empty one
		void TakeSlot(const uint8* P);
		void SaveChapter(bool bTalk);
		void LoadChapter();
		void RoomOpen(int32 Bank, int32 Msg, bool bMoney);
		void Money();                                                          // purse in the room
		void MoneyRoll(int32 Amount);
		void SaleFx();
		void KeeperSay(int32 Msg, bool bStill = true);                         // bStill: with the mouth shut
		void KeeperTell(int32 Msg, bool bArrow);
		bool KeeperAsk(int32 Msg, bool bStill = true);                         // the box stays open
		int32 SpotText(uint32 Table) const { return Data.Exe.S16(Table + TownSpot * 2); }
		uint8 WaitShop(TFunctionRef<void()> Draw);
		bool RoomMenu(int32& Sel);
		// List of N entries in Cols columns, three rows at a time; Entry draws one with its row DY lower. MenuSel and ListTop are set before.
		using FEntry = TFunctionRef<void(FUiLayer& L, int32 I, int32 Col, int32 DY, uint8 Colour)>;
		bool PickList(int32 N, int32 Cols, bool bSound, FEntry Entry);
		void ListFigure(FUiLayer& L, int32 X, int32 DY, uint8 Type);
		bool PickMember();
		bool PickPriced(const TArray<uint8>& Items, bool bSell);
		bool PickBuyer(const TArray<uint8>& Who, int32 Item);
		TArray<uint8> ItemsOf(int32 I) const;
		void ViewMembers();
		int32 HQ();
		void Shop();
		void Church();
		void ShopBuy(const TArray<uint8>& Items);
		void ShopSell();
		void ShopEquip();
		void ShopGive();
		void ChurchRevive();
		void ChurchPromote();
		void PromotionScene(int32 Old, int32 New);
		void Promote(int32 R);
		bool RosterSelect();
		bool RequireUnit(int32 Limit, int32 Id);
		void MoveRosterUnitFirst(int32 Id);
		// --- game over, ending (FD2Game_Ending.cpp) ------------------------
		void GameOver();
		void MonkLight();
		void Ending();
		void EndingCredits();
		void EndingStaff();
		void Page(FUiLayer& L, int32 Index, int32 X, int32 Y, int32 RowH);
		void Intro();
		void RunDebug(const FString& Cmd);                                     // automation test hooks
		void Poke(const FString& What);                                        // the same: what tools/cmp_game.py (poke) has changed in the original
		// --- development menu (FD2Game_Dev.cpp) ---------------------------------
		int32 DevStage = -1;             // chapter to go to instead of the title
		bool bDevTown = true;            // ... by way of the town before it
		bool bDevOwnParty = false;       // ... with the party there is
		bool bNoTalk = false;            // story talk is skipped by itself, as with Esc
		bool bDevGuard = false, bDevKill = false;   // the player's side takes no damage; its blows are deadly
		int32 DevStart();
		bool DevBlow(const FUnit& P, const FUnit& Q, int32& Dmg) const;
		void DevParty(int32 S);
		void DevLevel(FUnit& W, int32 Level);
		void DevDo(const FString& What);
		void DumpVoiceLines();                                                 // V0: export dialogue voice lines CSV
		void PlayAfm(int32 Index, int32 MsPerFrame, int32 Pal, bool bSkippable);

		// --- scripts (FD2Game_Scripts.cpp) --------------------------------------
		void StageIntro(int32 S);                                              // stgD table
		void StageOutro(int32 S);                                              // stgE table
		void VictoryCheck(int32 S, int32 I);                                   // stgA table
		void Event(int32 Id, int32 I);                                         // evtB table
		void DefaultVictory();
		void Prologue();
		void SpawnGroupFx(int32 Group);
		void SpawnFlash(int32 X, int32 Y, int32 Group);
		void WarpIn(int32 I, int32 X, int32 Y);
		void ScreenFlash();
		void ShakeScreen(int32 N);
		void LightBurst(int32 X, int32 Y, int32 R, int32 DR);
		void DimTo(int32 From, int32 Step);
		void Light(int32 V);
		void Darken(int32 V);
		void LightGoesOut();                                                   // white all over, then black
		void ScriptedDuel(int32 A, int32 D);
		int32 EpilogueCounter = 0;
	};
}
