#include "FD2Assets.h"

#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "TextureResource.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Async/ParallelFor.h"
#include "Modules/ModuleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

using namespace FD2;

FFD2Assets::FFD2Assets() {}
FFD2Assets::~FFD2Assets() {}

bool FFD2Assets::Init(const FString& InGameDir, const FString& InOverrideDir)
{
	GameDir = InGameDir;
	OverrideDir = InOverrideDir;
	const FString Ttf = FPaths::ConvertRelativePathToFull(OverrideDir / TEXT("ui/font.ttf"));
	if (HasArt() && FPaths::FileExists(Ttf))
	{
		const TSharedRef<FStandaloneCompositeFont> Font = MakeShared<FStandaloneCompositeFont>(NAME_None, Ttf, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		Font->FallbackTypeface.Typeface.AppendFont(NAME_None, FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);   // the Chinese letters that a Korean font has not
		Letters = Font;
	}
	bReady = OtherArc.Load(GameDir / TEXT("FDOTHER.DAT")) && ShapeArc.Load(GameDir / TEXT("FDSHAP.DAT"));
	DatoArc.Load(GameDir / TEXT("DATO.DAT"));
	FigArc.Load(GameDir / TEXT("FIGANI.DAT"));
	BgArc.Load(GameDir / TEXT("BG.DAT"));
	TaiArc.Load(GameDir / TEXT("TAI.DAT"));
	TitleArc.Load(GameDir / TEXT("TITLE.DAT"));
	AniArc.Load(GameDir / TEXT("ANI.DAT"));
	FFileHelper::LoadFileToArray(IconData, *(GameDir / TEXT("FDICON.B24")));
	if (bReady) Gfx::Lmi(OtherEntry(3), Remaps);
	return bReady;
}

const TArray<uint8>& FFD2Assets::OtherEntry(int32 Entry)
{
	if (const TArray<uint8>* Found = OtherCache.Find(Entry)) return *Found;
	return OtherCache.Add(Entry, OtherArc.Entry(Entry));
}

const FColor* FFD2Assets::Palette(int32 Entry)
{
	if (TArray<FColor>* Found = Palettes.Find(Entry)) return Found->GetData();
	TArray<FColor>& P = Palettes.Add(Entry);
	P.SetNum(256);
	TArray<uint8> Raw = OtherEntry(Entry < Moving ? Entry : 0);
	for (int32 I = 0; I < 48 && Entry >= Moving; ++I) Raw[0xe0 * 3 + I] = OtherEntry(0)[0xe0 * 3 + (I + (Entry - Moving) * 3) % 48] + 1;
	if (Raw.Num() >= 768) Gfx::Palette(Raw.GetData(), P.GetData());
	else for (int32 I = 0; I < 256; ++I) P[I] = FColor(I, I, I, 255);
	return P.GetData();
}

// ------------------------------------------------------------------ textures
UTexture2D* FFD2Assets::MakeTexture(int32 W, int32 H, const TArray<FColor>& Px, bool bSmooth)
{
	if (W <= 0 || H <= 0 || Px.Num() < W * H) return nullptr;
	UTexture2D* T = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
	if (!T) return nullptr;
	// original pixel art keeps hard pixels; high-resolution replacements are filtered
	T->Filter = bSmooth ? TF_Bilinear : TF_Nearest;
	T->SRGB = true;
	T->LODGroup = bSmooth ? TEXTUREGROUP_UI : TEXTUREGROUP_Pixels2D;
	T->NeverStream = true;
	FTexture2DMipMap& Mip = T->GetPlatformData()->Mips[0];
	void* Dst = Mip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(Dst, Px.GetData(), (SIZE_T)W * H * sizeof(FColor));
	Mip.BulkData.Unlock();
	T->UpdateResource();
	Textures.Add(TStrongObjectPtr<UTexture2D>(T));
	return T;
}

bool FFD2Assets::ReadPng(const FString& Rel, int32& OutW, int32& OutH, TArray<FColor>& Px) const
{
	if (OverrideDir.IsEmpty() || Rel.IsEmpty()) return false;
	const FString Path = OverrideDir / Rel;
	if (!FPaths::FileExists(Path)) return false;
	TArray<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path)) return false;
	IImageWrapperModule& M = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> Wr = M.CreateImageWrapper(Rel.EndsWith(TEXT(".jpg")) ? EImageFormat::JPEG : EImageFormat::PNG);
	TArray<uint8> Raw;
	if (!Wr.IsValid() || !Wr->SetCompressed(File.GetData(), File.Num()) || !Wr->GetRaw(ERGBFormat::BGRA, 8, Raw)) return false;
	OutW = (int32)Wr->GetWidth();
	OutH = (int32)Wr->GetHeight();
	Px.SetNumUninitialized(OutW * OutH);
	FMemory::Memcpy(Px.GetData(), Raw.GetData(), FMath::Min<int64>(Raw.Num(), (int64)Px.Num() * 4));
	return true;
}

UTexture2D* FFD2Assets::LoadPng(const FString& Rel, int32& OutW, int32& OutH, TArray<FColor>* OutPx)
{
	TArray<FColor> Px;
	if (!ReadPng(Rel, OutW, OutH, Px)) return nullptr;
	// the blue around a painted face turns into the blue of the talk box, or its edge would show; the panels of the new design show through it
	if (Rel.StartsWith(TEXT("portraits/")))
	{
		const FLinearColor Box(Palette(0)[0x4a].R, Palette(0)[0x4a].G, Palette(0)[0x4a].B);
		for (FColor& C : Px)
		{
			const FLinearColor P(C.R, C.G, C.B);
			const float Blue = FMath::Clamp((34.f - FLinearColor::Dist(P, FLinearColor(28, 65, 143))) / 16.f, 0.f, 1.f);
			const FLinearColor N = FMath::Lerp(P, Box, Letters ? 0.f : Blue);
			C = FColor(FMath::RoundToInt32(N.R), FMath::RoundToInt32(N.G), FMath::RoundToInt32(N.B), FMath::RoundToInt32(C.A * (Letters ? 1.f - Blue : 1.f)));
		}
	}
	if (OutPx) *OutPx = Px;
	UE_LOG(LogTemp, Log, TEXT("FD2 gfx override: %s (%dx%d)"), *Rel, OutW, OutH);
	return MakeTexture(OutW, OutH, Px, true);
}

FSlateBrush* FFD2Assets::MakeBrush(UTexture2D* Tex, const FBox2f& UV, float W, float H)
{
	TUniquePtr<FSlateBrush> B = MakeUnique<FSlateBrush>();
	B->SetResourceObject(Tex);
	B->ImageSize = FVector2D(W, H);
	B->DrawAs = ESlateBrushDrawType::Image;
	B->Tiling = ESlateBrushTileType::NoTile;
	B->SetUVRegion(UV);
	FSlateBrush* Raw = B.Get();
	Brushes.Add(MoveTemp(B));
	return Raw;
}

void FFD2Assets::ToColors(const FIndexed& Img, const FColor* Pal, TArray<FColor>& Out, const uint8* Remap, bool bGrey) const
{
	Out.SetNumUninitialized(Img.W * Img.H);
	for (int32 I = 0; I < Img.W * Img.H; ++I)
	{
		if (!Img.Mask[I]) { Out[I] = FColor(0, 0, 0, 0); continue; }
		uint8 C = Img.Px[I];
		if (Remap) C = Remap[C];
		if (bGrey) C = (uint8)((C & 7) + 0x18);
		Out[I] = Pal[C];
	}
}

FFD2Assets::FAtlas* FFD2Assets::BuildAtlas(const FString& Key, const TArray<FIndexed>& Cells, int32 Cols, int32 CellW, int32 CellH,
	const FColor* Pal, const uint8* Remap, bool bGrey, const FString& OverrideRel)
{
	if (TUniquePtr<FAtlas>* Found = Atlases.Find(Key)) return Found->Get();
	TUniquePtr<FAtlas> A = MakeUnique<FAtlas>();
	A->Cols = FMath::Max(1, Cols);
	A->Rows = FMath::Max(1, (Cells.Num() + A->Cols - 1) / A->Cols);
	A->CellW = CellW;
	A->CellH = CellH;
	A->Cells.SetNumZeroed(Cells.Num());
	// replacement sheet: same grid, any scale
	int32 OW = 0, OH = 0;
	TArray<FColor> OPx;
	if (!OverrideRel.IsEmpty())
	{
		UTexture2D* T = LoadPng(OverrideRel, OW, OH, bGrey ? &OPx : nullptr);
		if (T && bGrey)
		{
			for (FColor& C : OPx)
			{
				const uint8 L = (uint8)FMath::Clamp((C.R * 30 + C.G * 59 + C.B * 11) / 100, 0, 255);
				C = FColor(L * 3 / 4, L * 3 / 4, L * 3 / 4, C.A);
			}
			T = MakeTexture(OW, OH, OPx, true);
		}
		if (T)
		{
			A->Tex = T;
			A->bReplaced = true;
		}
	}
	if (!A->Tex)
	{
		const int32 W = A->Cols * CellW, H = A->Rows * CellH;
		TArray<FColor> Px;
		Px.SetNumZeroed(W * H);
		TArray<FColor> One;
		for (int32 I = 0; I < Cells.Num(); ++I)
		{
			const FIndexed& C = Cells[I];
			if (!C.IsValid()) continue;
			ToColors(C, Pal, One, Remap, bGrey);
			const int32 X0 = (I % A->Cols) * CellW, Y0 = (I / A->Cols) * CellH;
			for (int32 Y = 0; Y < FMath::Min(C.H, CellH); ++Y)
				FMemory::Memcpy(&Px[(Y0 + Y) * W + X0], &One[Y * C.W], FMath::Min(C.W, CellW) * sizeof(FColor));
		}
		A->Tex = MakeTexture(W, H, Px);
	}
	FAtlas* Raw = A.Get();
	Atlases.Add(Key, MoveTemp(A));
	return Raw;
}

FFD2Sprite FFD2Assets::CellOf(FAtlas& A, int32 Cell)
{
	FFD2Sprite S;
	if (!A.Tex || Cell < 0 || Cell >= A.Cells.Num()) return S;
	if (!A.Cells[Cell])
	{
		const float U0 = (float)(Cell % A.Cols) / A.Cols, V0 = (float)(Cell / A.Cols) / A.Rows;
		A.Cells[Cell] = MakeBrush(A.Tex, FBox2f(FVector2f(U0, V0), FVector2f(U0 + 1.f / A.Cols, V0 + 1.f / A.Rows)), A.CellW, A.CellH);
	}
	S.Brush = A.Cells[Cell];
	S.W = A.CellW;
	S.H = A.CellH;
	S.bReplaced = A.bReplaced;
	return S;
}

FFD2Sprite FFD2Assets::Single(const FString& Key, const FString& OverrideRel, TFunctionRef<bool(FIndexed&, const FColor*&)> Decode)
{
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	FFD2Sprite S;
	FIndexed Img;
	const FColor* Pal = nullptr;
	const bool bOk = Decode(Img, Pal);
	int32 OW = 0, OH = 0;
	if (UTexture2D* T = LoadPng(OverrideRel, OW, OH))
	{
		// logical size comes from the original image when there is one
		S.W = bOk ? Img.W : OW;
		S.H = bOk ? Img.H : OH;
		S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
		S.bReplaced = true;
	}
	else if (bOk && Img.IsValid())
	{
		TArray<FColor> Px;
		ToColors(Img, Pal ? Pal : Palette(0), Px);
		if (UTexture2D* T2 = MakeTexture(Img.W, Img.H, Px))
		{
			S.W = Img.W;
			S.H = Img.H;
			S.Brush = MakeBrush(T2, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
		}
	}
	Singles.Add(Key, S);
	return S;
}

// ------------------------------------------------------------------ map
FFD2Sprite FFD2Assets::StagePicture(int32 Stage, int32 X, int32 Y, int32 Tile, bool bWhite)
{
	const FString Name = X < 0 ? FString::Printf(TEXT("stages/stage_%02d.png"), Stage) : FString::Printf(TEXT("stages/stage_%02d_%02d_%02d_%03d.png"), Stage, X, Y, Tile);
	const FString Key = bWhite ? Name + TEXT("#white") : Name;
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	FFD2Sprite S;
	int32 OW = 0, OH = 0;
	if (bReady)
	{
		TArray<FColor> Px;
		UTexture2D* T = LoadPng(Name, OW, OH, bWhite ? &Px : nullptr);
		if (T && bWhite)
		{
			for (FColor& C : Px) C = FColor(255, 255, 255, C.A);
			T = MakeTexture(OW, OH, Px, true);
		}
		if (T)
		{
			S.W = OW;   // the caller stretches it over the whole map
			S.H = OH;
			S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), OW, OH);
			S.bReplaced = true;
		}
	}
	Singles.Add(Key, S);
	return S;
}

const TArray<FFD2StageLoop>& FFD2Assets::StageLoops(int32 Stage)
{
	if (const TArray<FFD2StageLoop>* Found = Loops.Find(Stage)) return *Found;
	TArray<FFD2StageLoop> Out;
	TArray<FString> Lines;
	const FString Path = OverrideDir / FString::Printf(TEXT("stages/stage_%02d_loops.txt"), Stage);
	if (bReady && HasArt() && FPaths::FileExists(Path)) FFileHelper::LoadFileToStringArray(Lines, *Path);
	for (const FString& Line : Lines)
	{
		TArray<FString> V;   // written by backgrounds/loops/stage.py install
		if (Line.ParseIntoArrayWS(V) != 13) continue;
		FFD2StageLoop L;
		const FString Name = TEXT("stages/loop_") + V[0];
		L.Sheet = Single(Name, Name + TEXT(".png"), [](FIndexed&, const FColor*&) { return false; });
		L.CellX = FCString::Atoi(*V[1]); L.CellY = FCString::Atoi(*V[2]); L.Tile = FCString::Atoi(*V[3]);
		L.X = FCString::Atof(*V[4]); L.Y = FCString::Atof(*V[5]); L.W = FCString::Atof(*V[6]); L.H = FCString::Atof(*V[7]);
		L.Cols = FMath::Max(1, FCString::Atoi(*V[8])); L.Frames = FMath::Max(1, FCString::Atoi(*V[9])); L.Fps = FCString::Atof(*V[10]);
		L.First = FCString::Atoi(*V[11]); L.bTurned = V[12] == TEXT("1");
		if (L.Sheet.IsValid()) Out.Add(L);
		else UE_LOG(LogTemp, Warning, TEXT("FD2: no picture %s.png"), *Name);
	}
	return Loops.Add(Stage, MoveTemp(Out));
}

FFD2Sprite FFD2Assets::UnitShadow()
{
	if (!HasArt()) return FFD2Sprite();   // as the original looks
	const FString Key = TEXT("unit_shadow");
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	constexpr int32 W = 128, H = 48;
	TArray<FColor> Px;
	Px.SetNumUninitialized(W * H);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const float DX = (X + 0.5f) / W * 2.f - 1.f, DY = (Y + 0.5f) / H * 2.f - 1.f;
			const float D = FMath::Clamp(1.f - (DX * DX + DY * DY), 0.f, 1.f);
			Px[Y * W + X] = FColor(0, 0, 0, (uint8)(200.f * FMath::Pow(D, 0.8f)));
		}
	}
	FFD2Sprite S;
	if (UTexture2D* T = MakeTexture(W, H, Px, true))
	{
		S.W = W;
		S.H = H;
		S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), W, H);
	}
	Singles.Add(Key, S);
	return S;
}

const TArray<FIndexed>& FFD2Assets::Tiles(int32 Set)
{
	if (const TArray<FIndexed>* Found = TileSets.Find(Set)) return *Found;
	TArray<FIndexed>& Cells = TileSets.Add(Set);
	Gfx::Tileset(ShapeArc.Entry(Set * 2), Cells);
	for (const FIndexed& C : Cells) for (uint8 P : C.Px) if (P >= 0xe0 && P <= 0xef) { WaterSets.Add(Set); return Cells; }
	return Cells;
}

float FFD2Assets::Water(int32 Set, int32 Index, int32 QX, int32 QY)
{
	const TArray<FIndexed>& Cells = Tiles(Set);
	int32 N = 0;
	for (int32 I = 0; I < 36 && Cells.IsValidIndex(Index) && Cells[Index].Px.Num() == 24 * 24; ++I)
	{
		const uint8 P = Cells[Index].Px[(QY * 6 + I / 6) * 24 + QX * 6 + I % 6];
		N += P >= 0xe0 && P <= 0xef;
	}
	return N / 36.f;
}

FFD2Sprite FFD2Assets::Tile(int32 Set, int32 Index, int32 Remap, int32 WaterPal)
{
	if (!bReady || Set < 0) return FFD2Sprite();
	const uint8* Table = Remaps.IsValidIndex(Remap) && Remaps[Remap].Num() >= 256 ? Remaps[Remap].GetData() : nullptr;
	const FString Base = FString::Printf(TEXT("tiles/tileset_%02d"), Set);
	const TArray<FIndexed>& Cells = Tiles(Set);
	const bool bWater = !Table && WaterSets.Contains(Set);   // the tables of lit cells lead to colours that stand still
	const FString Key = Table ? FString::Printf(TEXT("%s#r%d"), *Base, Remap) : bWater ? FString::Printf(TEXT("%s#w%d"), *Base, WaterPal) : Base;
	FAtlas* A = nullptr;
	if (TUniquePtr<FAtlas>* Found = Atlases.Find(Key)) A = Found->Get();
	if (!A)
	{
		if (Table)
		{
			// a replaced tileset cannot be colour-remapped; the caller tints it instead
			FFD2Sprite Plain = Tile(Set, Index, -1);
			if (Plain.bReplaced) return Plain;
		}
		A = BuildAtlas(Key, Cells, 16, 24, 24, Palette(bWater ? WaterPal : 0), Table, false, Table ? FString() : Base + TEXT("_sheet.png"));
	}
	return CellOf(*A, Index);
}

bool FFD2Assets::IconCell(int32 Type, int32 K, FIndexed& Out) const
{
	const int32 W = IconData[0] | (IconData[1] << 8), H = IconData[2] | (IconData[3] << 8), N = IconData[4] | (IconData[5] << 8);
	const int32 I = Type * 12 + K, P = 6 + I * 4;
	if (I >= N || P + 4 > IconData.Num()) return false;
	return Gfx::Rle(IconData, IconData[P] | (IconData[P + 1] << 8) | (IconData[P + 2] << 16) | (IconData[P + 3] << 24), Out, W, H);
}

static int32 ShadeOf(const FColor& C) { return 224 - (C.R * 30 + C.G * 59 + C.B * 11) * 224 / 25500; }

static FColor FlashColor(const FColor* Pal, int32 Color, int32 Shade, uint8 Alpha)
{
	const int32 K = Color > 0xff ? Shade / 32 + (Color >> 8) : 0, T = Color > 0xff ? Shade % 32 : 0;
	const FColor A = Pal[(uint8)((Color & 0xff) + (K & 7))], B = Pal[(uint8)((Color & 0xff) + ((K + 1) & 7))];
	return FColor(A.R + (B.R - A.R) * T / 32, A.G + (B.G - A.G) * T / 32, A.B + (B.B - A.B) * T / 32, Alpha);
}

FFD2Sprite FFD2Assets::IconPaint(int32 Type, int32 Cell, int32 Color)
{
	FFD2Sprite S = Icon(Type, Cell / 3, Cell % 3, false);
	if (!S.IsValid()) return S;
	const FString Key = FString::Printf(TEXT("icon#%d#%d#%x"), Type, Cell, Color);
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	const FColor* Pal = Palette(0);
	TArray<FColor> Px;
	int32 W = 0, H = 0;
	if (S.bReplaced)
	{
		FSheet* Sheet = IconSheets.Find(Type);
		if (!Sheet)
		{
			Sheet = &IconSheets.Add(Type);
			ReadPng(FString::Printf(TEXT("map_icons/char_%03d_sheet.png"), Type), Sheet->W, Sheet->H, Sheet->Px);
		}
		W = Sheet->W / 3;
		H = Sheet->H / 4;
		Px.SetNumUninitialized(W * H);
		for (int32 I = 0; I < Px.Num(); ++I)
		{
			const FColor& C = Sheet->Px[(Cell / 3 * H + I / W) * Sheet->W + Cell % 3 * W + I % W];
			Px[I] = FlashColor(Pal, Color, ShadeOf(C), C.A);
		}
	}
	else
	{
		FIndexed Img;
		if (!IconCell(Type, Cell, Img)) return S;
		W = Img.W;
		H = Img.H;
		Px.SetNumUninitialized(W * H);
		for (int32 I = 0; I < Px.Num(); ++I) Px[I] = Img.Mask[I] ? FlashColor(Pal, Color, (Img.Px[I] & 7) * 32, 255) : FColor(0, 0, 0, 0);
	}
	if (UTexture2D* T = MakeTexture(W, H, Px, S.bReplaced)) S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
	return Singles.Add(Key, S);
}

FFD2Sprite FFD2Assets::Disc()
{
	const FString Key = TEXT("disc");
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	constexpr int32 D = 512;
	TArray<FColor> Px;
	Px.SetNumUninitialized(D * D);
	for (int32 I = 0; I < D * D; ++I)
	{
		const float X = I % D + 0.5f - D / 2, Y = I / D + 0.5f - D / 2;
		Px[I] = FColor(255, 255, 255, (uint8)(255.f * FMath::Clamp(D / 2 - FMath::Sqrt(X * X + Y * Y), 0.f, 1.f)));
	}
	FFD2Sprite S;
	if (UTexture2D* T = MakeTexture(D, D, Px, true))
	{
		S.W = S.H = D;
		S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), D, D);
	}
	return Singles.Add(Key, S);
}

FFD2Sprite FFD2Assets::Icon(int32 Type, int32 Dir, int32 Frame, bool bGrey)
{
	if (!bReady || IconData.Num() < 10 || Type < 0) return FFD2Sprite();
	const FString Base = FString::Printf(TEXT("map_icons/char_%03d"), Type);
	const FString Key = bGrey ? Base + TEXT("#g") : Base;
	FAtlas* A = nullptr;
	if (TUniquePtr<FAtlas>* Found = Atlases.Find(Key)) A = Found->Get();
	if (!A)
	{
		const int32 W = IconData[0] | (IconData[1] << 8), H = IconData[2] | (IconData[3] << 8);
		TArray<FIndexed> Cells;
		Cells.SetNum(12);
		for (int32 K = 0; K < 12; ++K) IconCell(Type, K, Cells[K]);
		A = BuildAtlas(Key, Cells, 3, W, H, Palette(0), nullptr, bGrey, Base + TEXT("_sheet.png"));
		// replacement sheets have 2 px more than the 24 px cell on every side, for a swinging arm or a forward boot
		if (A->bReplaced) { A->CellW = W + 4; A->CellH = H + 4; }
	}
	return CellOf(*A, FMath::Clamp(Dir, 0, 3) * 3 + FMath::Clamp(Frame, 0, 2));
}

FFD2Sprite FFD2Assets::CursorShape(int32 Shape)
{
	if (!bReady) return FFD2Sprite();
	FAtlas* A = nullptr;
	if (TUniquePtr<FAtlas>* Found = Atlases.Find(TEXT("cursor"))) A = Found->Get();
	if (!A)
	{
		TArray<FIndexed> Cells;
		Gfx::Tileset(OtherEntry(1), Cells);
		const int32 W = Cells.Num() ? Cells[0].W : 24, H = Cells.Num() ? Cells[0].H : 24;
		A = BuildAtlas(TEXT("cursor"), Cells, 8, W, H, Palette(0), nullptr, false, TEXT("ui/cursor.png"));
	}
	return CellOf(*A, Shape);
}

// ------------------------------------------------------------------ portraits / battle
FFD2Sprite FFD2Assets::Portrait(int32 Type, int32 Picture, bool bMirror)
{
	if (!bReady || Type < 0) return FFD2Sprite();
	static const int32 File[4] = { 0, 2, 1, 6 };   // names of the replacements (3..5 belong to a dropped lip movement)
	const FString Key = FString::Printf(TEXT("portraits/face_%03d/%d"), Type, File[Picture & 3]);
	const FFD2Sprite S = Single(Key, Key + TEXT(".png"),
		[&](FIndexed& Img, const FColor*& Pal)
		{
			Pal = Palette(0);
			const TArray<uint8> D = DatoArc.Entry(Type);
			const TArray<uint32> T = Gfx::U32Table(D);
			if ((Picture & 3) >= T.Num() || !Gfx::Pcx(D, (int32)T[Picture & 3], Img, false)) return false;
			// the original paints its blue panel around the head: clear where the panels have the new design
			TArray<int32> Open;
			for (int32 I = 0; Letters.IsValid() && I < Img.Px.Num(); ++I) if (I % Img.W == 0 || I % Img.W == Img.W - 1 || I < Img.W || I >= Img.Px.Num() - Img.W) Open.Add(I);
			while (Open.Num())
			{
				const int32 I = Open.Pop(EAllowShrinking::No);
				if (!Img.Mask[I] || Pal[Img.Px[I]] != FColor(40, 68, 137)) continue;
				Img.Mask[I] = 0;
				if (I % Img.W) Open.Add(I - 1);
				if (I % Img.W < Img.W - 1) Open.Add(I + 1);
				if (I >= Img.W) Open.Add(I - Img.W);
				if (I < Img.Px.Num() - Img.W) Open.Add(I + Img.W);
			}
			return true;
		});
	if (!S.IsValid()) return Picture ? Portrait(Type, 0, bMirror) : S;
	if (!bMirror) return S;
	if (const FFD2Sprite* Found = Singles.Find(Key + TEXT("#m"))) return *Found;
	FFD2Sprite M = S;
	FSlateBrush* B = MakeBrush(CastChecked<UTexture2D>(S.Brush->GetResourceObject()), S.Brush->GetUVRegion(), S.W, S.H);
	B->Mirroring = ESlateBrushMirrorType::Horizontal;
	M.Brush = B;
	return Singles.Add(Key + TEXT("#m"), M);
}

static FString FigureDir(int32 Entry) { return FString::Printf(TEXT("battle_anim/fig_%03d_%c"), Entry / 3, TEXT("abc")[Entry % 3]); }
static FString EffectDir(int32 Entry) { return FString::Printf(TEXT("other/FDOTHER_%03d"), Entry); }

static void Crop(TArray<FColor>& Px, int32& W, int32& H, const FIntRect& Cut)
{
	if (Cut.Area() <= 0) return;
	for (int32 Y = 0; Y < Cut.Height(); ++Y) FMemory::Memmove(&Px[Y * Cut.Width()], &Px[(Cut.Min.Y + Y) * W + Cut.Min.X], Cut.Width() * sizeof(FColor));
	W = Cut.Width();
	H = Cut.Height();
	Px.SetNum(W * H);
}

FFD2Sprite FFD2Assets::InPalette(int32 Pal, const FFD2Sprite& Plain, const FString& Rel, TFunctionRef<bool(FIndexed&)> Decode, const FIntRect& Cut)
{
	if (Pal == 0 || !Plain.IsValid()) return Plain;
	const FString Key = FString::Printf(TEXT("%s@%d"), *Rel, Pal);
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	FFD2Sprite S = Plain;
	TArray<FColor> Px;
	int32 W = 0, H = 0;
	FIndexed Img;
	if (S.bReplaced && ReadPng(Rel + TEXT(".png"), W, H, Px))
	{
		Crop(Px, W, H, Cut);
		// only the bluish grey of palette 0x39 is asked for: fitted to what it makes of the original's pictures
		for (FColor& C : Px)
		{
			const float L = (C.R * 30 + C.G * 59 + C.B * 11) / 100.f;
			C.R = C.G = (uint8)(L * 0.9f);
			C.B = (uint8)FMath::Min(L * 0.95f + 20.f, 255.f);
		}
	}
	else if (Decode(Img))
	{
		ToColors(Img, Palette(Pal), Px);
		W = Img.W;
		H = Img.H;
	}
	if (UTexture2D* T = MakeTexture(W, H, Px, S.bReplaced)) S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
	return Singles.Add(Key, S);
}

FFD2Sprite FFD2Assets::Frame(bool bFx, int32 Entry, int32 Frame, int32 Pal)
{
	const FFD2AnimSet* An = bFx ? Effect(Entry) : Figure(Entry);
	if (!An || !An->Frames.IsValidIndex(Frame)) return FFD2Sprite();
	if (bFx && Entry == 0x3a && An->Frames[Frame].Sprite.bReplaced) return An->Frames[Frame].Sprite;   // the red boards of the staff: painted in palette 0x39 already
	return InPalette(Pal, An->Frames[Frame].Sprite, FString::Printf(TEXT("%s/frame_%02d"), *(bFx ? EffectDir(Entry) : FigureDir(Entry)), Frame), [&](FIndexed& Img)
	{
		FAnim Raw;
		if (!Gfx::Anim(bFx ? OtherEntry(Entry) : FigArc.Entry(Entry), Raw) || !Raw.Frames.IsValidIndex(Frame)) return false;
		Img = MoveTemp(Raw.Frames[Frame].Img);
		return true;
	}, An->Frames[Frame].Cut);
}

FFD2Sprite FFD2Assets::Backdrop(const FD2::FArchive& Arc, const TCHAR* Dir, int32 Id, int32 Remap, int32 Pal)
{
	if (!bReady || Id < 0) return FFD2Sprite();
	const FString Rel = FString::Printf(TEXT("%s/%02d"), Dir, Id);
	const FFD2Sprite Plain = Single(Rel, Rel + TEXT(".png"),
		[&](FIndexed& Img, const FColor*& P) { P = Palette(0); return Gfx::Single(Arc.Entry(Id), Img, true); });
	if (Pal) return InPalette(Pal, Plain, Rel, [&](FIndexed& Img) { return Gfx::Single(Arc.Entry(Id), Img, true); });
	// a replaced picture cannot be colour-remapped; the caller tints it instead
	if (Plain.bReplaced || !Remaps.IsValidIndex(Remap) || Remaps[Remap].Num() < 256) return Plain;
	return Single(FString::Printf(TEXT("%s#r%d"), *Rel, Remap), FString(),
		[&](FIndexed& Img, const FColor*& P)
		{
			P = Palette(0);
			if (!Gfx::Single(Arc.Entry(Id), Img, true)) return false;
			for (uint8& C : Img.Px) C = Remaps[Remap][C];
			return true;
		});
}

FFD2Sprite FFD2Assets::BattleBg(int32 Id, int32 Remap, int32 Pal) { return Backdrop(BgArc, TEXT("battle_bg"), Id, Remap, Pal); }
FFD2Sprite FFD2Assets::Platform(int32 Id, int32 Remap, int32 Pal) { return Backdrop(TaiArc, TEXT("battle_platform"), Id, Remap, Pal); }

FFD2Sprite FFD2Assets::Flash(int32 Entry, int32 Frame, int32 Color)
{
	const FFD2AnimSet* An = Figure(Entry);
	if (!An || !An->Frames.IsValidIndex(Frame)) return FFD2Sprite();
	const FString Key = FString::Printf(TEXT("flash#%d#%d#%x"), Entry, Frame, Color);
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	const FFD2AnimFrame& F = An->Frames[Frame];
	FFD2Sprite S = F.Sprite;
	const FColor* Pal = Palette(0);
	TArray<FColor> Px;
	Px.SetNumUninitialized(F.Shade.Num());
	for (int32 I = 0; I < Px.Num(); ++I) Px[I] = FlashColor(Pal, Color, F.Shade[I] & 0xff, F.Shade[I] >> 8);
	if (UTexture2D* T = F.ShadeW > 0 ? MakeTexture(F.ShadeW, Px.Num() / F.ShadeW, Px, S.bReplaced) : nullptr)
	{
		S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
	}
	return Singles.Add(Key, S);
}

FFD2Sprite FFD2Assets::TitleImage(int32 Index)
{
	if (!bReady || Index < 0) return FFD2Sprite();
	return Single(FString::Printf(TEXT("title/%02d"), Index), FString::Printf(TEXT("title/%02d.png"), Index),
		[&](FIndexed& Img, const FColor*& Pal) { Pal = Palette(8); return Gfx::Single(TitleArc.Entry(Index), Img, true); });
}

FFD2Sprite FFD2Assets::Lightning(int32 Entry)
{
	const FString Key = FString::Printf(TEXT("lightning#%d"), Entry);
	if (const FFD2Sprite* Found = Singles.Find(Key)) return *Found;
	FFD2Sprite S = Other(Entry, -1, 0x65);
	FIndexed Img;
	TArray<FColor> Own;
	int32 W = 0, H = 0;
	if (ReadPng(FString::Printf(TEXT("other/FDOTHER_%03d_lit.png"), Entry), W, H, Own))      // painted: the bolt alone, laid over the dark picture's place
	{
		if (UTexture2D* T = MakeTexture(W, H, Own, true)) S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
	}
	else if (Gfx::Single(OtherEntry(Entry), Img, true))
	{
		const FColor* Dark = Palette(0x65);
		const FColor* Lit = Palette(0x66);
		TArray<FColor> Px;
		ToColors(Img, Lit, Px);
		for (int32 I = 0; I < Px.Num(); ++I) if (Dark[Img.Px[I]] == Lit[Img.Px[I]]) Px[I].A = 0;
		if (UTexture2D* T = MakeTexture(Img.W, Img.H, Px, S.bReplaced)) S.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), S.W, S.H);
	}
	return Singles.Add(Key, S);
}

FFD2Sprite FFD2Assets::Cutscene(int32 Index, int32 Frame, int32 Pal)
{
	FFD2Sprite S;
	if (!bReady || Index < 0) return S;
	TUniquePtr<FCut>& Ptr = Cuts.FindOrAdd(Index);
	if (!Ptr) Ptr = MakeUnique<FCut>();
	FCut& C = *Ptr;
	TArray<FColor> Px;
	int32 W = 0, H = 0;
	// a replaced scene has a picture of its own for every frame, read when its turn comes
	if (C.bOwn && Frame != C.Frame && !ReadPng(FString::Printf(TEXT("cutscenes/ani_%d/frame_%03d.jpg"), Index, Frame), W, H, Px))
	{
		C.bOwn = false;
		C.Frame = -1;
		C.Tex = nullptr;
	}
	if (C.bOwn) C.Frame = Frame;
	else
	{
		// AFM frames are deltas: rewind when going backwards or when the starting palette changes
		if (C.Frame < 0 || Frame < C.Frame || Pal != C.Pal)
		{
			const TArray<uint8>& Raw = OtherEntry(Pal);
			if (!C.Player.Open(AniArc.Entry(Index), Raw.Num() >= 768 ? Raw.GetData() : nullptr)) return S;
			C.Frame = -1;
			C.Pal = Pal;
		}
		bool bChanged = !C.Tex;
		while (C.Frame < Frame && C.Player.Next()) { ++C.Frame; bChanged = true; }
		if (bChanged)
		{
			W = C.Player.Width();
			H = C.Player.Height();
			FColor Colors[256];
			Gfx::Palette(C.Player.Palette768(), Colors);
			Px.SetNumUninitialized(W * H);
			const TArray<uint8>& Scr = C.Player.Screen();
			for (int32 I = 0; I < W * H; ++I) Px[I] = Colors[Scr[I]];
		}
	}
	if (Px.Num())
	{
		if (!C.Tex)
		{
			C.Tex = MakeTexture(W, H, Px, C.bOwn);
			C.Brush = C.Tex ? MakeBrush(C.Tex, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), 320, 200) : nullptr;
		}
		else
		{
			FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
			uint8* Copy = (uint8*)FMemory::Malloc(W * H * 4);
			FMemory::Memcpy(Copy, Px.GetData(), W * H * 4);
			C.Tex->UpdateTextureRegions(0, 1, Region, W * 4, 4, Copy,
				[](uint8* Data, const FUpdateTextureRegion2D* R) { FMemory::Free(Data); delete R; });
		}
	}
	S.Brush = C.Brush;
	S.W = 320;
	S.H = 200;
	S.bReplaced = C.bOwn;
	return S;
}

const FFD2AnimSet* FFD2Assets::Figure(int32 Entry)
{
	if (!bReady || Entry < 0) return nullptr;
	return AnimSet(Figures, Entry, FigArc.Entry(Entry), FigureDir(Entry));
}

const FFD2AnimSet* FFD2Assets::Effect(int32 Entry)
{
	if (!bReady || Entry < 0) return nullptr;
	return AnimSet(Effects, Entry, OtherEntry(Entry), EffectDir(Entry));
}

const FFD2AnimSet* FFD2Assets::AnimSet(TMap<int32, TUniquePtr<FFD2AnimSet>>& Cache, int32 Entry, const TArray<uint8>& Data, const FString& Dir)
{
	if (TUniquePtr<FFD2AnimSet>* Found = Cache.Find(Entry))
	{
		(*Found)->Used = GFrameCounter;
		return Found->Get();
	}
	const double Start = FPlatformTime::Seconds();
	TUniquePtr<FFD2AnimSet> Set = MakeUnique<FFD2AnimSet>();
	const int32 OtherBrushes = Brushes.Num(), OtherTextures = Textures.Num();
	FAnim An;
	if (Gfx::Anim(Data, An) && An.Frames.Num())
	{
		Set->Start = An.Start;
		// replacement frames: every one on the union box of the animation, with a margin on all sides so that a blade tip or a glow is never cut
		constexpr int32 Margin = 8;
		int32 X0 = MAX_int32, Y0 = MAX_int32, X1 = MIN_int32, Y1 = MIN_int32;
		for (const FAnimFrame& F : An.Frames)
		{
			X0 = FMath::Min<int32>(X0, F.X); Y0 = FMath::Min<int32>(Y0, F.Y);
			X1 = FMath::Max<int32>(X1, F.X + F.Img.W); Y1 = FMath::Max<int32>(Y1, F.Y + F.Img.H);
		}
		const FIntRect Union(X0 - Margin, Y0 - Margin, X1 + Margin, Y1 + Margin);
		// a set has up to 33 pictures of 10 MB: read side by side, and of each only the whole original pixels with something in them (one more around for the filter)
		struct FPng { TArray<FColor> Px; int32 W = 0, H = 0; FIntRect Cut, Box; };
		TArray<FPng> Pngs;
		Pngs.SetNum(An.Frames.Num());
		FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));   // the other threads can only find it loaded
		ParallelFor(Pngs.Num(), [&](int32 I)
		{
			FPng& P = Pngs[I];
			P.Box = Union;
			if (!ReadPng(FString::Printf(TEXT("%s/frame_%02d.png"), *Dir, I), P.W, P.H, P.Px)) return;
			const int32 Unit = P.W / Union.Width();
			if (Unit < 1 || P.W != Union.Width() * Unit || P.H != Union.Height() * Unit) return;
			FIntRect Seen(Union.Width() - 1, Union.Height() - 1, 0, 0);
			for (int32 Y = 0; Y < P.H; ++Y) for (int32 X = 0; X < P.W; ++X) if (P.Px[Y * P.W + X].A) Seen.Include(FIntPoint(X / Unit, Y / Unit));
			if (Seen.Min.X > Seen.Max.X) Seen.Max = Seen.Min;   // an empty picture
			Seen = FIntRect((Seen.Min - FIntPoint(1, 1)).ComponentMax(FIntPoint(0, 0)), (Seen.Max + FIntPoint(2, 2)).ComponentMin(Union.Size()));
			P.Box = Seen + Union.Min;
			P.Cut = Seen * Unit;
			Crop(P.Px, P.W, P.H, P.Cut);
		});
		const FColor* Pal = Palette(0);
		for (int32 I = 0; I < An.Frames.Num(); ++I)
		{
			const FAnimFrame& F = An.Frames[I];
			auto& [Px, OW, OH, Cut, Box] = Pngs[I];
			FFD2AnimFrame Out;
			Out.Hit = F.Hit; Out.Sfx = F.Sfx; Out.Dur = F.Dur;
			Out.Sprite.bReplaced = OW > 0;
			if (!Out.Sprite.bReplaced && F.Img.IsValid())
			{
				ToColors(F.Img, Pal, Px);
				OW = F.Img.W; OH = F.Img.H;
				Box = FIntRect(F.X, F.Y, F.X + OW, F.Y + OH);
			}
			if (UTexture2D* T = MakeTexture(OW, OH, Px, Out.Sprite.bReplaced))
			{
				Out.X = (int16)Box.Min.X; Out.Y = (int16)Box.Min.Y;
				Out.Sprite.W = Box.Width(); Out.Sprite.H = Box.Height();
				Out.Sprite.Brush = MakeBrush(T, FBox2f(FVector2f(0, 0), FVector2f(1, 1)), Out.Sprite.W, Out.Sprite.H);
				Out.Cut = Cut;
				Set->Bytes += (int64)OW * OH * 4;
			}
			if (Out.Sprite.IsValid() && &Cache == &Figures)   // for Flash
			{
				// of replaced art at half size
				const int32 Step = Out.Sprite.bReplaced ? 2 : 1;
				Out.ShadeW = OW / Step;
				Out.Shade.SetNumUninitialized(Out.ShadeW * (OH / Step));
				for (int32 K = 0; K < Out.Shade.Num(); ++K)
				{
					const int32 At = K / Out.ShadeW * Step * OW + K % Out.ShadeW * Step;
					const FColor& C = Px[At];
					Out.Shade[K] = C.A << 8 | (Out.Sprite.bReplaced ? ShadeOf(C) : (F.Img.Px[At] & 7) * 32);
				}
			}
			Set->Frames.Add(MoveTemp(Out));
		}
	}
	// the pictures belong to the set and go with it: the sets not drawn for the longest time make room above 1 GB, but none that was drawn just now
	for (int32 I = OtherBrushes; I < Brushes.Num(); ++I) Set->Brushes.Add(MoveTemp(Brushes[I]));
	for (int32 I = OtherTextures; I < Textures.Num(); ++I) Set->Textures.Add(MoveTemp(Textures[I]));
	Brushes.SetNum(OtherBrushes);
	Textures.SetNum(OtherTextures);
	Set->Used = GFrameCounter;
	UE_LOG(LogTemp, Log, TEXT("FD2 animation %s: %d pictures, %.1f MB, %.2f s"), *Dir, Set->Frames.Num(), Set->Bytes / 1e6, FPlatformTime::Seconds() - Start);
	const FFD2AnimSet* Raw = Set.Get();
	Cache.Add(Entry, MoveTemp(Set));
	for (;;)
	{
		int64 Bytes = 0;
		TMap<int32, TUniquePtr<FFD2AnimSet>>* From = nullptr;
		int32 Oldest = 0;
		uint64 Used = MAX_uint64;
		for (auto* Sets : { &Figures, &Effects }) for (const auto& [Key, One] : *Sets)
		{
			Bytes += One->Bytes;
			if (One->Used < Used) { Used = One->Used; Oldest = Key; From = Sets; }
		}
		if (Bytes <= (int64)1 << 30 || Used + 60 > GFrameCounter) break;
		UE_LOG(LogTemp, Log, TEXT("FD2 animation %d dropped (%.0f MB in use)"), Oldest, Bytes / 1e6);
		From->Remove(Oldest);
	}
	return Raw;
}

// ------------------------------------------------------------------ FDOTHER
FFD2Sprite FFD2Assets::Other(int32 Entry, int32 Sub, int32 PalEntry, bool bKey0, bool bClear, int32 Remap)
{
	if (!bReady || Entry < 0) return FFD2Sprite();
	const bool bRemap = Remaps.IsValidIndex(Remap) && Remaps[Remap].Num() >= 256;
	const FString Rel = Sub < 0 ? FString::Printf(TEXT("other/FDOTHER_%03d"), Entry) : FString::Printf(TEXT("other/FDOTHER_%03d/%02d"), Entry, Sub);
	return Single(FString::Printf(TEXT("%s@%d%s%s"), *Rel, PalEntry, bClear ? TEXT("c") : TEXT(""), bRemap ? *FString::Printf(TEXT("#r%d"), Remap) : TEXT("")), Rel + TEXT(".png"),
		[&](FIndexed& Img, const FColor*& Pal)
		{
			Pal = Palette(PalEntry);
			const TArray<uint8>& D = OtherEntry(Entry);
			if (!(Sub < 0 ? Gfx::Single(D, Img, bKey0) : Gfx::Item(D, Sub, Img, bKey0, bClear))) return false;
			if (bRemap) for (uint8& C : Img.Px) C = Remaps[Remap][C];
			return true;
		});
}

FFD2Sprite FFD2Assets::Ui(const FString& Name)
{
	return Single(TEXT("ui/") + Name, FString::Printf(TEXT("ui/%s.png"), *Name), [](FIndexed&, const FColor*&) { return false; });
}

FFD2Sprite FFD2Assets::Colours()
{
	return Single(TEXT("colours"), FString(), [&](FIndexed& Img, const FColor*& Pal)
	{
		Pal = Palette(0);
		Img.Init(256, 1);
		for (int32 I = 0; I < 256; ++I) { Img.Px[I] = (uint8)I; Img.Mask[I] = 255; }
		return true;
	});
}
