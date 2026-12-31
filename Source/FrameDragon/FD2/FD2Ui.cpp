#include "FD2Ui.h"

namespace FD2
{
	FUiItem& FUiLayer::Add(FUiItem::EKind Kind, int32 PX, int32 PY, int32 A, int32 B)
	{
		FUiItem& I = Items.AddDefaulted_GetRef();
		I.Kind = Kind;
		I.X = PX;
		I.Y = PY;
		I.A = A;
		I.B = B;
		return I;
	}

	FUiItem& FUiLayer::Pic(int32 Item, int32 PX, int32 PY, int32 Entry, bool bClear)
	{
		FUiItem& I = Add(FUiItem::Pic, PX, PY, Entry, Item);
		I.bClear = bClear;
		return I;
	}

	FUiItem& FUiLayer::Face(int32 Type, int32 PX, int32 PY, bool bMirror)
	{
		FUiItem& I = Add(FUiItem::Face, PX, PY, Type);
		I.bMirror = bMirror;
		return I;
	}

	FUiItem& FUiLayer::Text(const FString& S, int32 PX, int32 PY, uint8 Colour, int32 MaxW)
	{
		FUiItem& I = Add(FUiItem::Text, PX, PY);
		I.S = S;
		I.Colour = Colour;
		I.W = MaxW;
		return I;
	}

	void FUiLayer::Box(int32 PX, int32 PY, int32 Cols, int32 Rows)
	{
		FUiItem& I = Add(FUiItem::Box, PX, PY);
		I.W = Cols;
		I.H = Rows;
	}

	FUiLayer FUiLayer::Pieces(const FUiItem& Box) const
	{
		FUiLayer L = *this;
		L.Items.Reset();
		const int32 PX = Box.X, PY = Box.Y, Cols = Box.W, Rows = Box.H, R = PX + 3 + Cols * 16, B = PY + 3 + Rows * 16;
		L.Pic(1, PX, PY);
		L.Pic(2, R, PY);
		L.Pic(3, PX, B);
		L.Pic(4, R, B);
		L.Pic(5, PX + 3, PY);
		L.Pic(6, R - 16, PY);
		L.Pic(7, PX + 3, B);
		L.Pic(8, R - 16, B);
		L.Pic(0xe, PX, PY + 3);
		L.Pic(0xf, R, PY + 3);
		L.Pic(0x10, PX, B - 16);
		L.Pic(0x11, R, B - 16);
		for (int32 I = 1; I < Cols - 1; ++I)
		{
			L.Pic(9, PX + 3 + I * 16, PY);
			L.Pic(0xc, PX + 3 + I * 16, B);
		}
		for (int32 J = 1; J < Rows - 1; ++J)
		{
			L.Pic(10, PX, PY + 3 + J * 16);
			L.Pic(0xb, R, PY + 3 + J * 16);
		}
		for (int32 J = 0; J < Rows; ++J)
			for (int32 I = 0; I < Cols; ++I) L.Pic(0xd, PX + 3 + I * 16, PY + 3 + J * 16);
		return L;
	}

	void FUiLayer::Number(int32 V, int32 Digits, int32 PX, int32 PY, int32 Base)
	{
		V = FMath::Max(V, 0);
		if (Digits == 3 && V > 999) { Pic(Base + 10, PX, PY); return; }
		if (Digits == 2 && V > 99) { Pic(0x5d, PX, PY); return; }
		for (int32 K = Digits - 1; K >= 0; --K, V /= 10) Pic(Base + V % 10, PX + K * 6, PY);
	}

	void FUiLayer::NumberOf(int32 V, int32 Max, int32 Digits, int32 PX, int32 PY)
	{
		Number((int16)V, Digits, PX, PY, V == Max ? 0x1f : 0x2a);   // MP can fall below zero and shows as 0 then
	}

	void FUiLayer::Gauge(int32 V, int32 Max, int32 PX, int32 PY, int32 Base)
	{
		if (Max == 0) return;
		const int32 N = V ? (int16)V * 0x65 / Max + 1 : 0;
		if (N)
		{
			Pic(Base, PX, PY);
			if (N > 1) Pic(Base + 1, PX + 1, PY).W = N - 1;
			Pic(Base + 2, PX + FMath::Max(N, 1), PY);
		}
		else
		{
			Pic(0x1d, PX + 1, PY).W = 0x65;
			Pic(0x1e, PX + 0x66, PY);
		}
	}

	FVector2D FUiLayer::Origin(const FVector2D& Cell) const
	{
		const FVector2D To = bOnMap ? Cell : FVector2D(X, Y);
		auto Way = [&](double From, double Dest) { return From - FMath::TruncToDouble((From - Dest) * Step / FMath::Abs(Steps)); };
		if (Steps > 0) return FVector2D(Way(Cell.X, To.X), Way(Cell.Y, To.Y));
		if (Steps < 0) return FVector2D(Way(To.X, Cell.X), Way(To.Y, Cell.Y));
		return To;
	}
}
