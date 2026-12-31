#include "FD2Gfx.h"

namespace FD2
{
	static uint16 RdU16(const TArray<uint8>& D, int32 Off) { return (uint16)(D[Off] | (D[Off + 1] << 8)); }
	static uint32 RdU32(const TArray<uint8>& D, int32 Off)
	{
		return (uint32)D[Off] | ((uint32)D[Off + 1] << 8) | ((uint32)D[Off + 2] << 16) | ((uint32)D[Off + 3] << 24);
	}

	void Gfx::Palette(const uint8* Raw, FColor Out[256])
	{
		for (int32 I = 0; I < 256; ++I)
		{
			auto C = [](uint8 V) { return (uint8)FMath::Min(255, V * 255 / 63); };
			Out[I] = FColor(C(Raw[I * 3]), C(Raw[I * 3 + 1]), C(Raw[I * 3 + 2]), 255);
		}
	}

	bool Gfx::Rle(const TArray<uint8>& D, int32 Off, FIndexed& Out, int32 W, int32 H, int32* OutEnd)
	{
		if (W == 0)
		{
			if (Off < 0 || Off + 4 > D.Num()) return false;
			W = RdU16(D, Off);
			H = RdU16(D, Off + 2);
			Off += 4;
		}
		if (W <= 0 || H <= 0 || W > 1024 || H > 1024) return false;
		Out.Init(W, H);
		int32 P = Off;
		const int32 N = D.Num();
		for (int32 Y = 0; Y < H; ++Y)
		{
			int32 X = 0;
			uint8* Row = &Out.Px[Y * W];
			uint8* MRow = &Out.Mask[Y * W];
			while (X < W)
			{
				if (P >= N) return false;
				const uint8 B = D[P++];
				const int32 Cnt = (B & 0x3f) + 1;
				switch (B >> 6)
				{
				case 3:
					X += Cnt;
					break;
				case 2:
					if (P + Cnt > N) return false;
					for (int32 I = 0; I < Cnt; ++I) if (X + I < W) { Row[X + I] = D[P + I]; MRow[X + I] = 255; }
					P += Cnt; X += Cnt;
					break;
				case 1:
				{
					if (P >= N) return false;
					const uint8 V = D[P++];
					for (int32 I = 0; I < Cnt; ++I) if (X + 2 * I + 1 < W) { Row[X + 2 * I + 1] = V; MRow[X + 2 * I + 1] = 255; }
					X += 2 * Cnt;
					break;
				}
				default:
				{
					if (P >= N) return false;
					const uint8 V = D[P++];
					for (int32 I = 0; I < Cnt; ++I) if (X + I < W) { Row[X + I] = V; MRow[X + I] = 255; }
					X += Cnt;
					break;
				}
				}
				if (X > W + 1) return false;
			}
		}
		if (OutEnd) *OutEnd = P;
		return true;
	}

	bool Gfx::Pcx(const TArray<uint8>& D, int32 Off, FIndexed& Out, bool bKey0, int32* OutEnd)
	{
		if (Off < 0 || Off + 4 > D.Num()) return false;
		const int32 W = RdU16(D, Off), H = RdU16(D, Off + 2);
		if (W <= 0 || H <= 0 || W > 1024 || H > 1024) return false;
		Out.Init(W, H);
		const int32 Total = W * H;
		int32 P = Off + 4, I = 0;
		while (I < Total)
		{
			if (P >= D.Num()) return false;
			const uint8 B = D[P++];
			if (B >= 0xc1)
			{
				if (P >= D.Num()) return false;
				const uint8 V = D[P++];
				const int32 Cnt = B - 0xc0;
				if (I + Cnt > Total) return false;
				for (int32 K = 0; K < Cnt; ++K) Out.Px[I++] = V;
			}
			else
			{
				Out.Px[I++] = B;
			}
		}
		for (int32 K = 0; K < Total; ++K) Out.Mask[K] = (!bKey0 || Out.Px[K]) ? 255 : 0;
		if (OutEnd) *OutEnd = P;
		return true;
	}

	bool Gfx::Raw(const TArray<uint8>& D, int32 Off, FIndexed& Out, int32* OutEnd)
	{
		if (Off < 0 || Off + 4 > D.Num()) return false;
		const int32 W = RdU16(D, Off), H = RdU16(D, Off + 2);
		if (W <= 0 || H <= 0 || Off + 4 + W * H > D.Num()) return false;
		Out.Init(W, H);
		FMemory::Memcpy(Out.Px.GetData(), &D[Off + 4], W * H);
		FMemory::Memset(Out.Mask.GetData(), 255, W * H);
		if (OutEnd) *OutEnd = Off + 4 + W * H;
		return true;
	}

	bool Gfx::Single(const TArray<uint8>& D, FIndexed& Out, bool bKey0)
	{
		if (D.Num() < 5) return false;
		const int32 W = RdU16(D, 0), H = RdU16(D, 2);
		if (W <= 0 || H <= 0 || W > 1024 || H > 1024) return false;
		int32 End = 0;
		// A compressed piece can be exactly as long as an uncompressed one (the digits 6 and 9 of the battle panel), so RLE comes first;
		// the one pixel wide bar columns are the other way round: read as RLE nothing would be drawn.
		if (Rle(D, 0, Out, 0, 0, &End) && End == D.Num() && Out.Mask.Contains(255)) return true;
		if (D.Num() == W * H + 4) return Raw(D, 0, Out);
		if (Pcx(D, 0, Out, bKey0 && W * H < 64000, &End) && End == D.Num()) return true;
		Out = FIndexed();
		return false;
	}

	bool Gfx::IsTileset(const TArray<uint8>& D)
	{
		if (D.Num() < 10) return false;
		const int32 W = RdU16(D, 0), H = RdU16(D, 2), N = RdU16(D, 4);
		if (W <= 0 || H <= 0 || W > 64 || H > 64 || N <= 0 || N >= 4096 || D.Num() < 6 + 4 * N) return false;
		const uint32 First = RdU32(D, 6);
		return First == (uint32)(6 + 4 * N) || First == (uint32)(6 + 4 * (N + 1));
	}

	bool Gfx::Tileset(const TArray<uint8>& D, TArray<FIndexed>& Out)
	{
		if (!IsTileset(D)) return false;
		const int32 W = RdU16(D, 0), H = RdU16(D, 2), N = RdU16(D, 4);
		Out.SetNum(N);
		for (int32 I = 0; I < N; ++I)
		{
			const int32 O = (int32)RdU32(D, 6 + I * 4);
			if (!Rle(D, O, Out[I], W, H)) Out[I].Init(W, H);
		}
		return true;
	}

	bool Gfx::IsAnim(const TArray<uint8>& D)
	{
		if (D.Num() < 12 || D[0] == 0) return false;
		const int32 N = D[0];
		if (D.Num() < 8 + 4 * N || RdU32(D, 8) != (uint32)(8 + 4 * N)) return false;
		uint32 Prev = 0;
		for (int32 I = 0; I < N; ++I)
		{
			const uint32 O = RdU32(D, 8 + I * 4);
			if (O + 13 > (uint32)D.Num() || O < Prev) return false;
			Prev = O;
		}
		return true;
	}

	bool Gfx::Anim(const TArray<uint8>& D, FAnim& Out)
	{
		if (!IsAnim(D)) return false;
		const int32 N = D[0];
		Out.Start = D[2];
		Out.Frames.SetNum(N);
		for (int32 I = 0; I < N; ++I)
		{
			const int32 O = (int32)RdU32(D, 8 + I * 4);
			FAnimFrame& F = Out.Frames[I];
			F.X = (int16)RdU16(D, O);
			F.Y = (int16)RdU16(D, O + 2);
			F.Hit = D[O + 4];
			F.Sfx = D[O + 5];
			F.Dur = D[O + 6];
			if (!Rle(D, O + 9, F.Img)) return false;
		}
		return true;
	}

	bool Gfx::Lmi(const TArray<uint8>& D, TArray<TArray<uint8>>& Out)
	{
		if (D.Num() < 10 || D[0] != 'L' || D[1] != 'M' || D[2] != 'I' || D[3] != '1') return false;
		const int32 N = RdU16(D, 4);
		if (D.Num() < 6 + 4 * (N + 1)) return false;
		Out.SetNum(N);
		for (int32 I = 0; I < N; ++I)
		{
			const int32 A = (int32)RdU32(D, 6 + I * 4), B = (int32)RdU32(D, 6 + (I + 1) * 4);
			if (A < 0 || B > D.Num() || B < A) return false;
			Out[I] = TArray<uint8>(&D[A], B - A);
		}
		return true;
	}

	TArray<uint32> Gfx::U32Table(const TArray<uint8>& D)
	{
		TArray<uint32> T;
		if (D.Num() < 8) return T;
		const uint32 First = RdU32(D, 0);
		if (First < 4 || First % 4 || First > (uint32)D.Num() || First / 4 > 4096) return T;
		for (uint32 I = 0; I < First / 4; ++I)
		{
			const uint32 O = RdU32(D, I * 4);
			if (O > (uint32)D.Num() || (T.Num() && O < T.Last())) { T.Reset(); return T; }
			T.Add(O);
		}
		return T;
	}

	bool Gfx::Item(const TArray<uint8>& D, int32 Sub, FIndexed& Out, bool bKey0, bool bClear)
	{
		auto One = [&](int32 From, int32 To)
		{
			if (Sub < 0 || From < 0 || To > D.Num() || To <= From || !Single(TArray<uint8>(&D[From], To - From), Out, bKey0)) return false;
			for (int32 I = 0; I < Out.Px.Num() && bClear; ++I) if (Out.Px[I] == 0) Out.Mask[I] = 0;
			return true;
		};
		if (D.Num() < 10 || Sub < 0) return false;
		const bool bLmi = FMemory::Memcmp(D.GetData(), "LMI1", 4) == 0;
		if (bLmi || FMemory::Memcmp(D.GetData(), "LLLLLL", 6) == 0)
		{
			// 'LMI1' has its number of items, the nested archive only offsets, the first one giving the table size
			const int32 N = bLmi ? RdU16(D, 4) : ((int32)RdU32(D, 6) - 6) / 4, At = 6 + Sub * 4;
			if (Sub >= N || At + 4 > D.Num()) return false;
			return One((int32)RdU32(D, At), bLmi || Sub + 1 < N ? (int32)RdU32(D, At + 4) : D.Num());
		}
		if (IsTileset(D))
		{
			TArray<FIndexed> Cells;
			Tileset(D, Cells);
			if (!Cells.IsValidIndex(Sub)) return false;
			Out = Cells[Sub];
			return true;
		}
		const TArray<uint32> T = U32Table(D);
		return T.IsValidIndex(Sub) && One((int32)T[Sub], T.IsValidIndex(Sub + 1) ? (int32)T[Sub + 1] : D.Num());
	}

	// ------------------------------------------------------------------ AFM
	bool FAfmPlayer::Open(const TArray<uint8>& InData, const uint8* StartPalette768)
	{
		Data = InData;
		if (Data.Num() < 0xad || Data[0] != 'A' || Data[1] != 'F' || Data[2] != 'M') return false;
		Frames = RdU16(Data, 0xa5);
		W = RdU16(Data, 0xa7);
		H = RdU16(Data, 0xa9);
		if (W <= 0 || H <= 0 || W > 640 || H > 480) return false;
		Scr.SetNumZeroed(W * H);
		if (StartPalette768) FMemory::Memcpy(Pal, StartPalette768, 768);
		else FMemory::Memzero(Pal, 768);
		Pos = 0xad;
		Frame = 0;
		return true;
	}

	bool FAfmPlayer::Next()
	{
		if (Frame >= Frames || Pos + 8 > Data.Num()) return false;
		const int32 Size = RdU16(Data, Pos);
		const int32 Ops = (int16)RdU16(Data, Pos + 2);
		Pos += 8;
		int32 Q = Pos;
		const int32 N = Data.Num();
		const int32 ScrN = Scr.Num();
		for (int32 K = 0; K < Ops && Q < N; ++K)
		{
			const uint8 Op = Data[Q++];
			switch (Op)
			{
			case 0: FMemory::Memset(Pal, Data[Q++], 768); break;
			case 1: if (Q + 768 <= N) FMemory::Memcpy(Pal, &Data[Q], 768); Q += 768; break;
			case 2:
			case 6:
			{
				uint8* Buf = Op == 2 ? Pal : Scr.GetData();
				const int32 Lim = Op == 2 ? 768 : ScrN;
				int32 I = 0;
				while (I < Lim && Q < N)
				{
					const uint8 B = Data[Q++];
					if ((B & 0xc0) == 0xc0)
					{
						const int32 Cnt = B & 0x3f;
						const uint8 V = Q < N ? Data[Q++] : 0;
						for (int32 R = 0; R < Cnt && I < Lim; ++R) Buf[I++] = V;
					}
					else
					{
						Buf[I++] = B;
					}
				}
				break;
			}
			case 3:
			{
				const int32 Cnt = Data[Q++];
				for (int32 R = 0; R < Cnt && Q + 2 <= N; ++R)
				{
					const int32 At = Data[Q] * 3, Len = Data[Q + 1] * 3;
					Q += 2;
					for (int32 I = 0; I < Len && At + I < 768 && Q + I < N; ++I) Pal[At + I] = Data[Q + I];
					Q += Len;
				}
				break;
			}
			case 4: FMemory::Memset(Scr.GetData(), Data[Q++], ScrN); break;
			case 5: if (Q + ScrN <= N) FMemory::Memcpy(Scr.GetData(), &Data[Q], ScrN); Q += ScrN; break;
			case 7:
			{
				const int32 Cnt = RdU16(Data, Q); Q += 2;
				for (int32 R = 0; R < Cnt && Q + 3 <= N; ++R, Q += 3)
				{
					const int32 At = RdU16(Data, Q);
					if (At < ScrN) Scr[At] = Data[Q + 2];
				}
				break;
			}
			case 8:
			{
				const int32 Cnt = RdU16(Data, Q); Q += 2;
				for (int32 R = 0; R < Cnt && Q + 4 <= N; ++R, Q += 4)
				{
					const int32 At = RdU16(Data, Q), Len = Data[Q + 2];
					for (int32 I = 0; I < Len && At + I < ScrN; ++I) Scr[At + I] = Data[Q + 3];
				}
				break;
			}
			case 9:
			{
				const int32 Cnt = RdU16(Data, Q); Q += 2;
				for (int32 R = 0; R < Cnt && Q + 3 <= N; ++R)
				{
					const int32 At = RdU16(Data, Q), Len = Data[Q + 2];
					Q += 3;
					for (int32 I = 0; I < Len && At + I < ScrN && Q + I < N; ++I) Scr[At + I] = Data[Q + I];
					Q += Len;
				}
				break;
			}
			default:
				Frame = Frames;
				return false;
			}
		}
		Pos += Size;
		++Frame;
		return true;
	}
}
