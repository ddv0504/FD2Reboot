// Decoders for the original FD2 graphics formats, ported from the FD2.EXE blitters.
// Everything works on the bytes of the user's own DAT files; nothing is shipped.
#pragma once

#include "CoreMinimal.h"

namespace FD2
{
	// 8-bit indexed image with coverage (Mask 0 = transparent, 255 = drawn).
	struct FIndexed
	{
		int32 W = 0, H = 0;
		TArray<uint8> Px;
		TArray<uint8> Mask;
		bool IsValid() const { return W > 0 && H > 0 && Px.Num() == W * H; }
		void Init(int32 InW, int32 InH)
		{
			W = InW; H = InH;
			Px.Init(0, W * H);
			Mask.Init(0, W * H);
		}
	};

	struct FAnimFrame
	{
		int16 X = 0, Y = 0;
		uint8 Hit = 0;   // 1 = damage lands on this frame
		uint8 Sfx = 0;   // sound effect id (0 none)
		uint8 Dur = 0;   // length in 18.2 Hz ticks
		FIndexed Img;
	};

	struct FAnim
	{
		uint8 Start = 0; // first frame of the looping/attack part
		TArray<FAnimFrame> Frames;
	};

	namespace Gfx
	{
		// VGA 6-bit palette (768 bytes) to 8-bit colours.
		void Palette(const uint8* Raw768, FColor Out[256]);

		bool Rle(const TArray<uint8>& D, int32 Off, FIndexed& Out, int32 W = 0, int32 H = 0, int32* OutEnd = nullptr);
		bool Pcx(const TArray<uint8>& D, int32 Off, FIndexed& Out, bool bKey0, int32* OutEnd = nullptr);
		// u16 w,h + w*h raw bytes.
		bool Raw(const TArray<uint8>& D, int32 Off, FIndexed& Out, int32* OutEnd = nullptr);
		// A self-describing raw / RLE / PCX image that consumes the whole blob.
		bool Single(const TArray<uint8>& D, FIndexed& Out, bool bKey0);

		// u16 w,h,count + u32 offsets (FDSHAP tile graphics, FDOTHER cursor shapes).
		bool IsTileset(const TArray<uint8>& D);
		bool Tileset(const TArray<uint8>& D, TArray<FIndexed>& Out);

		// u8 count,?,start,? ; u32 frame offsets at +8; frame = u16 x,y, u8 hit,sfx,dur,?,? + RLE.
		bool IsAnim(const TArray<uint8>& D);
		bool Anim(const TArray<uint8>& D, FAnim& Out);

		// 'LMI1' u16 count + (count + 1) u32 offsets; returns the items.
		bool Lmi(const TArray<uint8>& D, TArray<TArray<uint8>>& Out);

		// u32 offset table whose first entry is the table size (DATO portraits); empty if not one.
		TArray<uint32> U32Table(const TArray<uint8>& D);

		// Picture Sub of an FDOTHER entry that is any of these containers or a nested archive; bClear: colour 0 of a raw one is not drawn.
		bool Item(const TArray<uint8>& D, int32 Sub, FIndexed& Out, bool bKey0, bool bClear = false);
	}

	class FAfmPlayer
	{
	public:
		bool Open(const TArray<uint8>& InData, const uint8* StartPalette768);
		int32 NumFrames() const { return Frames; }
		int32 Width() const { return W; }
		int32 Height() const { return H; }
		// Applies the next frame; false at the end.
		bool Next();
		const TArray<uint8>& Screen() const { return Scr; }
		const uint8* Palette768() const { return Pal; }
	private:
		TArray<uint8> Data;
		TArray<uint8> Scr;
		uint8 Pal[768] = {};
		int32 Frames = 0, Frame = 0, W = 0, H = 0, Pos = 0;
	};
}
