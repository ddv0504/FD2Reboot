// Runtime graphics for the FD2 port.
// Images are decoded from the user's original DAT files when they are needed; a PNG with the same
// relative name under FD2Data/gfx (the layout written by tools/extract_gfx.py) replaces the original
// image at any resolution. All positions stay in original 320x200 screen pixels.
#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "FD2Data.h"
#include "FD2Gfx.h"

class UTexture2D;
struct FCompositeFont;

// A drawable image: brush (texture + UV region) and its size in original screen pixels.
struct FFD2Sprite
{
	const FSlateBrush* Brush = nullptr;
	float W = 0.f, H = 0.f;
	bool bReplaced = false;   // comes from FD2Data/gfx (palette effects are approximated with tints)
	bool IsValid() const { return Brush != nullptr; }
};

// A moving picture on a painted stage map: a sheet with Frames pictures, Cols in a row; the place in cells of the map.
struct FFD2StageLoop
{
	FFD2Sprite Sheet;
	int32 CellX = 0, CellY = 0, Tile = 0;   // shown while this cell has this tile
	float X = 0.f, Y = 0.f, W = 0.f, H = 0.f, Fps = 0.f;
	int32 Cols = 1, Frames = 1, First = 0;
	bool bTurned = false;                   // mirrored
};

// One animation frame placed on the 320x200 screen.
struct FFD2AnimFrame
{
	FFD2Sprite Sprite;
	int16 X = 0, Y = 0;
	FIntRect Cut;              // part of the replacement file that is kept (pixels of the file), empty = all of it
	uint8 Hit = 0, Sfx = 0, Dur = 0;
	TArray<uint16> Shade;      // per pixel: high byte = opacity, low byte = 32 * its place in its palette ramp, 0 (light) .. 7 (dark) (FFD2Assets::Flash)
	int32 ShadeW = 0;
};

struct FFD2AnimSet
{
	uint8 Start = 0;
	TArray<FFD2AnimFrame> Frames;
	TArray<TUniquePtr<FSlateBrush>> Brushes;
	TArray<TStrongObjectPtr<UTexture2D>> Textures;
	int64 Bytes = 0;           // of the textures
	uint64 Used = 0;           // GFrameCounter when it was last asked for
	bool IsValid() const { return Frames.Num() > 0; }
};

class FFD2Assets
{
public:
	FFD2Assets();
	~FFD2Assets();

	bool Init(const FString& GameDir, const FString& OverrideDir);
	bool IsReady() const { return bReady; }

	// --- palettes / tables
	static constexpr int32 Moving = 0x100;                         // + 0..15: palette 0 after so many steps of the water
	const FColor* Palette(int32 OtherEntry = 0);
	int32 NumRemaps() const { return Remaps.Num(); }

	// --- map
	bool HasArt() const { return !OverrideDir.IsEmpty(); }       // false with -FD2OriginalGfx
	// Remake (user 12/28 "우선 게임내 UI디자인부터 바꾸는 작업"): letters of the new design (FD2Data/gfx/ui/font.ttf); none: the UI looks like the original's
	const TSharedPtr<const FCompositeFont>& UiFont() const { return Letters; }
	FFD2Sprite Ui(const FString& Name);                          // FD2Data/gfx/ui/<Name>.png, its size is that of the file
	FFD2Sprite Tile(int32 Set, int32 Index, int32 Remap = -1, int32 WaterPal = 0);   // Remap = FDOTHER[3] colour table, WaterPal = 0 or Moving + 0..15
	float Water(int32 Set, int32 Index, int32 QX, int32 QY);
	FFD2Sprite Icon(int32 Type, int32 Dir, int32 Frame, bool bGrey);
	FFD2Sprite IconPaint(int32 Type, int32 Cell, int32 Color);
	// white disc, tinted by the caller (light of map spells)
	FFD2Sprite Disc();
	FFD2Sprite CursorShape(int32 Shape);
	// Remake: one painted picture for a whole stage map (FD2Data/gfx/stages/stage_NN.png, any resolution), or what one cell of it shows with another tile:
	// a roof that covers units, an opened chest (stage_NN_XX_YY_TTT.png; bWhite = only its shape)
	FFD2Sprite StagePicture(int32 Stage, int32 X = -1, int32 Y = 0, int32 Tile = 0, bool bWhite = false);
	// Remake (user 12/31): pictures that move on a painted map, fire, pillars of light, a screen: FD2Data/gfx/stages/stage_NN_loops.txt, sheets loop_<name>.png
	const TArray<FFD2StageLoop>& StageLoops(int32 Stage);
	// Remake: soft round shadow drawn under map units
	FFD2Sprite UnitShadow();

	// --- people / battle
	FFD2Sprite Portrait(int32 Type, int32 Picture, bool bMirror = false);   // DATO picture: 0 still, 1 and 2 talking, 3 eyes closed
	FFD2Sprite BattleBg(int32 Id, int32 Remap = -1, int32 Pal = 0);
	FFD2Sprite Platform(int32 Id, int32 Remap = -1, int32 Pal = 0);
	const FFD2AnimSet* Figure(int32 Entry);                        // FIGANI entry (type * 3 + k)
	FFD2Sprite Flash(int32 Entry, int32 Frame, int32 Color);       // figure frame in one palette colour, or above 0xff in a palette ramp (FBattleFig::Flash)
	const FFD2AnimSet* Effect(int32 Entry);                        // FDOTHER effect animation
	FFD2Sprite Frame(bool bFx, int32 Entry, int32 Frame, int32 Pal);   // one picture of either, in the FDOTHER palette Pal

	// --- anything else in FDOTHER (Sub = -1 for a single image, else the item of a container)
	FFD2Sprite Other(int32 Entry, int32 Sub = -1, int32 PalEntry = 0, bool bKey0 = true, bool bClear = false, int32 Remap = -1);   // Remap = FDOTHER[3] colour table, not for replaced pictures
	// The 256 colours of palette 0 side by side: rectangles in exact colours (a vertex colour would lose the dark ones)
	FFD2Sprite Colours();
	FFD2Sprite TitleImage(int32 Index);
	// what a picture of the opening shows in palette 0x66 only: all of it is black in 0x65
	FFD2Sprite Lightning(int32 Entry);
	// ANI.DAT cut-scene frame (decoded sequentially; Pal = FDOTHER palette the scene starts from)
	FFD2Sprite Cutscene(int32 Index, int32 Frame, int32 Pal);

	const TArray<uint8>& OtherEntry(int32 Entry);

private:
	struct FAtlas
	{
		UTexture2D* Tex = nullptr;
		int32 Cols = 1, Rows = 1;
		float CellW = 0, CellH = 0;    // logical size of one cell
		bool bReplaced = false;
		TArray<FSlateBrush*> Cells;    // lazily created
	};

	UTexture2D* MakeTexture(int32 W, int32 H, const TArray<FColor>& Px, bool bSmooth = false);
	bool ReadPng(const FString& Rel, int32& OutW, int32& OutH, TArray<FColor>& Px) const;
	UTexture2D* LoadPng(const FString& Rel, int32& OutW, int32& OutH, TArray<FColor>* OutPx = nullptr);
	bool IconCell(int32 Type, int32 K, FD2::FIndexed& Out) const;
	FSlateBrush* MakeBrush(UTexture2D* Tex, const FBox2f& UV, float W, float H);
	FFD2Sprite CellOf(FAtlas& A, int32 Cell);
	void ToColors(const FD2::FIndexed& Img, const FColor* Pal, TArray<FColor>& Out, const uint8* Remap = nullptr, bool bGrey = false) const;
	const TArray<FD2::FIndexed>& Tiles(int32 Set);
	FAtlas* BuildAtlas(const FString& Key, const TArray<FD2::FIndexed>& Cells, int32 Cols, int32 CellW, int32 CellH,
		const FColor* Pal, const uint8* Remap, bool bGrey, const FString& OverrideRel);
	FFD2Sprite Backdrop(const FD2::FArchive& Arc, const TCHAR* Dir, int32 Id, int32 Remap, int32 Pal);
	FFD2Sprite InPalette(int32 Pal, const FFD2Sprite& Plain, const FString& Rel, TFunctionRef<bool(FD2::FIndexed&)> Decode, const FIntRect& Cut = FIntRect());
	FFD2Sprite Single(const FString& Key, const FString& OverrideRel, TFunctionRef<bool(FD2::FIndexed&, const FColor*&)> Decode);

	bool bReady = false;
	FString GameDir, OverrideDir;
	TSharedPtr<const FCompositeFont> Letters;
	FD2::FArchive OtherArc, ShapeArc, DatoArc, FigArc, BgArc, TaiArc, TitleArc, AniArc;
	struct FCut
	{
		FD2::FAfmPlayer Player;
		int32 Frame = -1, Pal = -1;
		bool bOwn = true;       // shown from replacement pictures, until one is missing
		UTexture2D* Tex = nullptr;
		FSlateBrush* Brush = nullptr;
	};
	TMap<int32, TUniquePtr<FCut>> Cuts;
	TMap<int32, TArray<FFD2StageLoop>> Loops;
	TArray<uint8> IconData;
	struct FSheet { TArray<FColor> Px; int32 W = 0, H = 0; };
	TMap<int32, FSheet> IconSheets;   // replacement sheets of units that IconPaint has painted
	TMap<int32, TArray<uint8>> OtherCache;
	TMap<int32, TArray<FColor>> Palettes;
	TArray<TArray<uint8>> Remaps;
	TMap<int32, TArray<FD2::FIndexed>> TileSets;
	TSet<int32> WaterSets;   // those with water

	TMap<FString, TUniquePtr<FAtlas>> Atlases;
	TMap<FString, FFD2Sprite> Singles;
	TMap<int32, TUniquePtr<FFD2AnimSet>> Figures, Effects;
	const FFD2AnimSet* AnimSet(TMap<int32, TUniquePtr<FFD2AnimSet>>& Cache, int32 Entry, const TArray<uint8>& Data, const FString& Dir);
	TArray<TUniquePtr<FSlateBrush>> Brushes;
	TArray<TStrongObjectPtr<UTexture2D>> Textures;
};
