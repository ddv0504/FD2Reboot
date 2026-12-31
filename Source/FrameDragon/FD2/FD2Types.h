// FD2 (Flame Dragon Knights 2) - shared types.
// Field offsets mirror the original 0x50-byte unit record so ported logic and the
// original save format line up byte for byte.
#pragma once

#include "CoreMinimal.h"

namespace FD2
{
	// BIOS scan codes used by the original input loops.
	enum EScan : uint8
	{
		SC_None = 0x00,
		SC_Esc = 0x01,
		SC_Enter = 0x1c,
		SC_G = 0x22,
		SC_Space = 0x39,
		SC_F1 = 0x3b,
		SC_F2 = 0x3c,
		SC_Home = 0x47,
		SC_Up = 0x48,
		SC_PgUp = 0x49,
		SC_Left = 0x4b,
		SC_Right = 0x4d,
		SC_Down = 0x50,
		SC_Ins = 0x52,
		SC_Del = 0x53,
		SC_KpEnter = 0xe0,
	};

	// Facing / step direction codes (unit +0x03, walk scripts, path output).
	enum EDir : uint8 { Dir_Down = 0, Dir_Left = 1, Dir_Up = 2, Dir_Right = 3 };

	// Unit +0x06 side.
	enum ESide : uint8 { Side_Enemy = 0, Side_Ally = 1, Side_Player = 2 };

	// Unit +0x05 flags.
	enum EUnitFlag : uint8 { UF_Gone = 0x01, UF_Hidden = 0x04, UF_Acted = 0x80 };

	// Item slot flags (unit +0x0a + 2*i).
	enum ESlotFlag : uint8 { Slot_Equipped = 0x40, Slot_Empty = 0x80 };

#pragma pack(push, 1)
	struct FUnit
	{
		uint8 X;          // 0x00
		uint8 Y;          // 0x01
		uint8 Sprite;     // 0x02 icon slot there; here the type of the map figure where a scene changes Type but not the figure, else 0
		uint8 Dir;        // 0x03
		uint8 Step;       // 0x04 walk animation step 0..6
		uint8 Flags;      // 0x05
		uint8 Side;       // 0x06
		uint8 Type;       // 0x07 character / monster type (portrait, growth, FIGANI)
		uint8 Id;         // 0x08 unique id (name = system text 1+Id)
		uint8 U09;        // 0x09
		struct FSlot { uint8 Flag; uint8 Item; } Slot[8]; // 0x0a..0x19
		uint8 Spells[5];  // 0x1a..0x1e learned spell bitfield
		uint8 Race;       // 0x1f
		uint8 Class;      // 0x20 (movement type / class)
		uint8 Level;      // 0x21
		uint8 Status[6];  // 0x22 AP up, 0x23 DP up, 0x24 DX up, 0x25 poison, 0x26 paralysis, 0x27 silence
		uint8 U28[9];     // 0x28..0x30
		uint8 DropType;   // 0x31 0 item, 1 gold, 2 event, 3 text, 0xff none
		uint16 DropValue; // 0x32
		uint8 AI;         // 0x34 low nibble AI mode, high bits flags
		uint8 AIArg1;     // 0x35
		uint8 AIArg2;     // 0x36
		int16 APBase;     // 0x37
		int16 DPBase;     // 0x39
		uint8 MV;         // 0x3b
		uint8 Exp;        // 0x3c
		uint8 AIArg3;     // 0x3d
		int16 DXBase;     // 0x3e
		uint16 HP;        // 0x40
		uint16 HPMax;     // 0x42
		uint16 MP;        // 0x44
		uint16 MPMax;     // 0x46
		int16 AP;         // 0x48
		int16 DP;         // 0x4a
		int16 HIT;        // 0x4c
		int16 EV;         // 0x4e

		uint8* Raw() { return reinterpret_cast<uint8*>(this); }
		const uint8* Raw() const { return reinterpret_cast<const uint8*>(this); }
		uint8 Figure() const { return Sprite ? Sprite : Type; }
	};
#pragma pack(pop)
	static_assert(sizeof(FUnit) == 0x50, "FD2 unit record must be 0x50 bytes");

	constexpr int32 MaxUnits = 96;      // 0x1e00 / 0x50
	constexpr int32 MaxRoster = 32;     // 0xa00 / 0x50
	constexpr int32 StateSize = 0x8a3;  // stage state block
	constexpr int32 SaveSize = 0x59cb;  // FD2.SAV

	// Text control codes inside FDTXT glyph streams.
	enum ETextCode : int16
	{
		TC_End = -1, TC_NewLine = -2, TC_Page = -3, TC_Arg1 = -4, TC_Arg2 = -5, TC_Number = -6,
		TC_PortraitTopById = -0x11, TC_PortraitBottomById = -0x12, TC_PortraitTopByUnit = -0x13,
		TC_PortraitBottomByUnit = -0x14,
	};
}
