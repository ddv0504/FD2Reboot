// Boxes, icons, numbers and texts the original draws on its 320 x 200 screen. The logic builds them as lists of drawing calls;
// SFD2Overlay plays the lists in the window, FD2Trace into plain bytes to compare them with the original.
#pragma once

#include "CoreMinimal.h"

namespace FD2
{
	struct FUiItem
	{
		enum EKind : uint8
		{
			Pic,      // item B of the FDOTHER entry A (B < 0: the entry is one picture); W > 1: this many times side by side (columns of a gauge); H > 0: only H of its rows, from Row on
			Face,     // picture B of the portrait A: 0 still, 1 and 2 talking, 3 eyes closed
			Unit,     // map figure of the type A facing down: idle, or its picture B - 1
			Figure,   // unit A of the map where it stands, once more
			Ground,   // map cell (A, B)
			Fill,     // W x H in Colour
			Map,      // the whole ground, smaller: A / 128 of its pixels on one of the screen, (X, Y) / 128 in the middle of the map window
			Text,     // S in Colour with its shadow; B: colour of the cell behind each letter; W > 0: squeezed into this width; Size: see below
			Frame,    // picture B of the FDOTHER animation A, (X, Y) away from its own place on the screen
			Battler,  // the same from FIGANI
			Box       // panel with W x H fields of 16 pixels in its frame: one picture of the new design, or Pieces of the original
		};
		EKind Kind = Pic;
		uint8 Colour = 0;
		uint8 Size = 6;         // of the letters, in sixths (a translation that needs more room)
		bool bClear = false;    // raw picture whose colour 0 is not drawn
		bool bMirror = false;   // face looking the other way; X is its left edge all the same
		bool bGrey = false;     // figure without colours
		bool bShadow = false;   // remake: the figure stands on the ground
		uint8 Only = 0;         // 1: belongs to the pictures of the original, 2: to the new design (FD2Data/gfx/ui), 0: to both
		int32 X = 0, Y = 0, W = 0, H = 0, A = 0, B = 0, Row = 0;
		int32 Thing = -1;       // number of the item this icon stands for: the original has three for all of them, the new design one for each (ui/item_<nn>)
		FString S;
	};

	struct FUiLayer
	{
		TArray<FUiItem> Items;
		int32 X = 0, Y = 0;                          // everything in it is moved by this
		FIntRect Clip = FIntRect(0, 0, 320, 200);
		bool bOnMap = false;                         // belongs to the cell of the cursor and grows with the map
		int32 Step = 0, Steps = 0;                   // Steps > 0: this far on its way from that cell to (X, Y); < 0: from there back to the cell

		FUiItem& Pic(int32 Item, int32 PX, int32 PY, int32 Entry = 5, bool bClear = false);
		FUiItem& Icon(int32 Item, int32 PX, int32 PY) { return Pic(Item, PX, PY, 2, true); }
		FUiItem& Face(int32 Type, int32 PX, int32 PY, bool bMirror);
		FUiItem& Text(const FString& S, int32 PX, int32 PY, uint8 Colour = 0xcd, int32 MaxW = 0);
		FUiItem& Add(FUiItem::EKind Kind, int32 PX, int32 PY, int32 A = 0, int32 B = 0);
		void Box(int32 PX, int32 PY, int32 Cols, int32 Rows);
		FUiLayer Pieces(const FUiItem& Box) const;
		void Number(int32 V, int32 Digits, int32 PX, int32 PY, int32 Base);
		void NumberOf(int32 V, int32 Max, int32 Digits, int32 PX, int32 PY);
		void Gauge(int32 V, int32 Max, int32 PX, int32 PY, int32 Base);
		// Where its (0, 0) is; Cell = left upper corner of the cell of the cursor on the screen
		FVector2D Origin(const FVector2D& Cell) const;
	};
}
