#include "FD2Overlay.h"

#include "FD2Director.h"
#include "FD2DevMenu.h"
#include "FD2Host.h"
#include "FD2Assets.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "GlobalShader.h"
#include "OneColorShader.h"
#include "PixelShaderUtils.h"
#include "RHIStaticStates.h"

using namespace FD2;

namespace
{
	class FDarken : public ICustomSlateElement
	{
	public:
		FDarken(float InAmount, const FSlateRect& InRect) : Amount(InAmount), Rect(InRect) {}
		virtual void Draw_RenderThread(FRDGBuilder& GraphBuilder, const FDrawPassInputs& Inputs) override
		{
			FIntRect View(FMath::RoundToInt(Rect.Left + Inputs.ElementsOffset.X), FMath::RoundToInt(Rect.Top + Inputs.ElementsOffset.Y),
				FMath::RoundToInt(Rect.Right + Inputs.ElementsOffset.X), FMath::RoundToInt(Rect.Bottom + Inputs.ElementsOffset.Y));
			View.Clip(FIntRect(FIntPoint::ZeroValue, Inputs.OutputTexture->Desc.Extent));
			if (View.IsEmpty()) return;
			const FGlobalShaderMap* Shaders = GetGlobalShaderMap(GMaxRHIFeatureLevel);
			TOneColorPixelShaderMRT::FPermutationDomain One;
			One.Set<TOneColorPixelShaderMRT::TOneColorPixelShaderNumOutputs>(1);
			auto* Params = GraphBuilder.AllocParameters<TOneColorPixelShaderMRT::FParameters>();
			const float By = FMath::Abs(Amount);
			Params->DrawColorMRT[0] = FLinearColor(By, By, By, 0.f);
			Params->RenderTargets[0] = FRenderTargetBinding(Inputs.OutputTexture, ERenderTargetLoadAction::ELoad);
			FPixelShaderUtils::AddFullscreenPass(GraphBuilder, Shaders, RDG_EVENT_NAME("FD2Darken"), TShaderMapRef<TOneColorPixelShaderMRT>(Shaders, One), Params, View,
				Amount < 0 ? TStaticBlendState<CW_RGB, BO_Add, BF_One, BF_One>::GetRHI() : TStaticBlendState<CW_RGB, BO_ReverseSubtract, BF_One, BF_One>::GetRHI());
		}
	private:
		float Amount;
		FSlateRect Rect;
	};

	struct FPainter
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geo;
		const FSlateBrush* Brush;
		mutable int32 Layer;
		float S;       // layout scale (design size 1280x720)
		FVector2D Size;
		TSharedPtr<const FCompositeFont> Letters;

		void Box(float X, float Y, float W, float H, const FLinearColor& C) const
		{
			FSlateDrawElement::MakeBox(Out, ++Layer, Geo.ToPaintGeometry(FVector2D(W * S, H * S), FSlateLayoutTransform(FVector2D(X * S, Y * S))), Brush, ESlateDrawEffect::None, C);
		}
		FSlateFontInfo Font(float Pt) const
		{
			const float High = FMath::Max(4.f, Pt * S);
			return Letters ? FSlateFontInfo(Letters, High) : FCoreStyle::GetDefaultFontStyle("Regular", High);
		}
		FVector2D Measure(const FString& T, float Pt) const
		{
			const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
			const FVector2D R = M->Measure(T, Font(Pt));
			return R / FMath::Max(S, 0.01f);
		}
		void Text(const FString& T, float X, float Y, float Pt, const FLinearColor& C, int32 L = 1) const
		{
			FSlateDrawElement::MakeText(Out, (Layer += L), Geo.ToPaintGeometry(FVector2D(4000.f, Pt * 2.f * S), FSlateLayoutTransform(FVector2D(X * S, Y * S))), T, Font(Pt), ESlateDrawEffect::None, C);
		}
		void Shadowed(const FString& T, float X, float Y, float Pt, const FLinearColor& C) const
		{
			Text(T, X + 2, Y + 2, Pt, FLinearColor(0, 0, 0, 0.85f));
			Text(T, X, Y, Pt, C, 2);
		}
		void Centered(const FString& T, float CX, float Y, float Pt, const FLinearColor& C) const
		{
			const FVector2D M = Measure(T, Pt);
			Shadowed(T, CX - M.X * 0.5f, Y, Pt, C);
		}
	};

	// Original 320x200 screen, scaled to fit the widget and centred.
	struct FScreen
	{
		FSlateWindowElementList& Out;
		const FGeometry& Geo;
		const FSlateBrush* White;
		int32& Layer;
		float Px;          // widget units per original pixel
		FVector2D Org;     // widget position of pixel (0,0)

		FPaintGeometry Rect(float X, float Y, float W, float H) const
		{
			return Geo.ToPaintGeometry(FVector2D(W * Px, H * Px), FSlateLayoutTransform(Org + FVector2D(X, Y) * Px));
		}
		void Sprite(const FFD2Sprite& S, float X, float Y, const FLinearColor& Tint = FLinearColor::White) const
		{
			if (!S.Brush) return;
			FSlateDrawElement::MakeBox(Out, ++Layer, Rect(X, Y, S.W, S.H), S.Brush, ESlateDrawEffect::None, Tint);
		}
		void Stretch(const FFD2Sprite& S, float X, float Y, float W, float H, const FLinearColor& Tint = FLinearColor::White) const
		{
			if (!S.Brush || W <= 0 || H <= 0) return;
			FSlateDrawElement::MakeBox(Out, ++Layer, Rect(X, Y, W, H), S.Brush, ESlateDrawEffect::None, Tint);
		}
		void Fill(float X, float Y, float W, float H, const FLinearColor& C) const
		{
			FSlateDrawElement::MakeBox(Out, ++Layer, Rect(X, Y, W, H), White, ESlateDrawEffect::None, C);
		}
		// screen pixel -> design units of the UI painter
		FVector2D Design(float X, float Y, float S) const { return (Org + FVector2D(X, Y) * Px) / FMath::Max(S, 0.01f); }
		void PushClip(float X, float Y, float W, float H) const { Out.PushClip(FSlateClippingZone(Rect(X, Y, W, H))); }
		void PopClip() const { Out.PopClip(); }
	};

	// What the FDOTHER[3] colour tables 0x0b.. (fire 0x0b, lightning 0x0f, death 0x13, each fading out over three more) do to a
	// battle backdrop, for replaced pictures: a colour washed over the backdrop and a multiplier for the platform. Fitted to
	// the original tables over all BG.DAT pictures.
	struct FBackdropTint { FColor Wash; FLinearColor Platform; };
	const FBackdropTint BackdropTints[] = {
		{ FColor(255, 40, 0, 62), FLinearColor(1.00f, 0.69f, 0.51f) },   // fire
		{ FColor(242, 64, 12, 43), FLinearColor(1.00f, 0.84f, 0.68f) },
		{ FColor(228, 61, 36, 16), FLinearColor(1.00f, 0.92f, 0.89f) },
		{ FColor(197, 59, 92, 2), FLinearColor(1.00f, 0.99f, 0.99f) },
		{ FColor(0, 46, 224, 63), FLinearColor(0.52f, 0.68f, 1.00f) },   // lightning
		{ FColor(0, 45, 243, 41), FLinearColor(0.63f, 0.79f, 1.00f) },
		{ FColor(0, 24, 123, 28), FLinearColor(0.77f, 0.81f, 0.95f) },
		{ FColor(11, 24, 86, 5), FLinearColor(0.96f, 0.96f, 0.99f) },
		{ FColor(241, 255, 248, 51), FLinearColor(1.00f, 1.00f, 1.00f) },   // death
		{ FColor(244, 255, 241, 38), FLinearColor(1.00f, 1.00f, 1.00f) },
		{ FColor(249, 255, 229, 20), FLinearColor(1.00f, 1.00f, 1.00f) },
	};

	// What the FDOTHER[3] colour tables 0..10 (light of map spells) do to ground and units: a colour washed over them. Fitted to
	// the original tables over the ground of all stages.
	const FColor LightWash[11] = { FColor(255, 247, 250, 84), FColor(255, 251, 255, 75), FColor(242, 228, 236, 76), FColor(255, 245, 250, 61),
		FColor(255, 241, 249, 50), FColor(254, 241, 237, 48), FColor(255, 255, 255, 34), FColor(244, 249, 207, 31), FColor(255, 255, 211, 21),
		FColor(203, 214, 163, 20), FColor(0, 0, 0, 0) };

	// Map window of the original: 312x192 px (13x8 tiles of 24 px) at (4,4).
	constexpr float MapX0 = 4.f, MapY0 = 4.f, BaseTilePx = 24.f, MapWinW = 312.f, MapWinH = 192.f;

	float GetMapScale()
	{
		return AFD2Director::MapScale();
	}

	// Size of the map unit sprites, anchored at the feet (bottom centre); -FD2IconScale= / [FD2] IconScale, 1 = original.
	// It was 1.15 (user 11/01) while the sprites were smaller than the original's; the sheets of 12/28 have its exact size.
	float GetIconScale()
	{
		static float V = -1.f;
		if (V < 0.f)
		{
			V = 1.f;
			if (!FParse::Value(FCommandLine::Get(), TEXT("FD2IconScale="), V) && GConfig) GConfig->GetFloat(TEXT("FD2"), TEXT("IconScale"), V, GGameIni);
			V = FMath::Clamp(V, 0.5f, 2.f);
		}
		return V;
	}

	// Remake (user 11/01 "캐릭터 스프라이트를 커서에 맞게 아래로 커서 아래줄에 맞게"): units drawn this many original pixels lower
	// than the original 6 px lift, so the feet (cell bottom = tile row 18) rest on the cursor's bottom line (rows 21-22 of the
	// 24 px cursor); the shadow moves with them. -FD2IconDrop= / [FD2] IconDrop, 0 = original
	float GetIconDrop()
	{
		static float V = -1.f;
		if (V < 0.f)
		{
			V = 3.f;
			if (!FParse::Value(FCommandLine::Get(), TEXT("FD2IconDrop="), V) && GConfig) GConfig->GetFloat(TEXT("FD2"), TEXT("IconDrop"), V, GGameIni);
			V = FMath::Clamp(V, 0.f, 6.f);
		}
		return V;
	}

	// a map figure in the cell whose left upper corner is (PX, PY); a replacement sheet has a margin around every picture
	void DrawFigure(const FScreen& Scr, const FFD2Sprite& Sp, float PX, float PY, float Scale)
	{
		const float K = Scale * GetIconScale(), T = BaseTilePx * Scale, SW = Sp.W * K, SH = Sp.H * K, Pad = (Sp.H - BaseTilePx) * 0.5f * K;
		Scr.Stretch(Sp, PX + (T - SW) * 0.5f, PY + T - SH + Pad, SW, SH);
	}

	// Remake (user 10/30 "발밑에 그림자 표시"): a soft shadow on the ground, (CX, CY) = its middle
	void DrawShadow(const FScreen& Scr, FFD2Assets& A, float CX, float CY, float Tile, bool bFly = false)
	{
		const float SW = Tile * (bFly ? 0.45f : 0.62f), SH = Tile * (bFly ? 0.14f : 0.2f);
		Scr.Stretch(A.UnitShadow(), CX - SW * 0.5f, CY - SH * 0.5f, SW, SH);
	}

	// Remake (user 12/28 "마을에서의 캐릭터 그림자 추가"): the painted towns have a low sun at the upper left, so a figure there also throws
	// its shape down to the right; a few of different lengths over each other make the far end soft
	void DrawCast(const FScreen& Scr, FFD2Assets& A, const FFD2Sprite& Sp, float PX, float PY)
	{
		if (!Sp.Brush || !A.UnitShadow().IsValid()) return;
		Scr.PushClip(MapX0, MapY0, MapWinW, MapWinH);
		const float Ground = PY + BaseTilePx - 1.f, Feet = (Sp.H + BaseTilePx) * 0.5f - 1.f;   // of the screen, of the picture
		for (int32 K = 0; K < 6; ++K)
		{
			const float Long = 0.24f + 0.015f * K, Slant = 0.7f + 0.04f * K;
			const FSlateRenderTransform Lie(FMatrix2x2(1.f, 0.f, -Slant, -Long), FVector2D(Slant, Long) * Feet * Scr.Px);
			FSlateDrawElement::MakeBox(Scr.Out, ++Scr.Layer, Scr.Geo.ToPaintGeometry(FVector2D(Sp.W, Sp.H) * Scr.Px,
				FSlateLayoutTransform(Scr.Org + FVector2D(PX + (BaseTilePx - Sp.W) * 0.5f, Ground) * Scr.Px), Lie, FVector2D::ZeroVector), Sp.Brush, ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.13f));
		}
		DrawShadow(Scr, A, PX + BaseTilePx * 0.5f, Ground, BaseTilePx * 1.2f);
		Scr.PopClip();
	}

	constexpr float SeaSway = 0.035f, SeaLight = 28.f;   // painted water: movement in tiles, how much of 255 the light takes off and gives back

	int32 WaterPalette(const FGame* G) { return G->bWaterStill ? 0 : FFD2Assets::Moving + G->Water; }

	FVector2D CursorCell(const FGame* G, const FVector2D& Scroll);
	void PlayLayer(const FScreen& Scr, const FUiLayer& L, FGame* G, FFD2Assets& A, const FVector2D& Scroll);
	void PaintLoops(const FScreen& Scr, FGame* G, FFD2Assets& A, float X, float Y, float CellPx, const FIntRect& Cells);

	void PaintMap(const FScreen& Scr, FGame* G, FFD2Assets& A, const FVector2D& Scroll, double Now)
	{
		const FMapFxUI& Fx = G->UI.MapFx;
		const float UnitScale = GetMapScale();
		const float TilePx = BaseTilePx * UnitScale;
		const int32 Toggle = G->Toggle, Slow = G->FrameB, Phase = G->RangePhase, WaterPal = WaterPalette(G);
		const int32 RangeRemap = G->Data.Exe.U8(0x441a97 + Phase);
		const float Pulse = 0.5f + 0.5f * FMath::Sin((float)Now * 6.f);
		const FLinearColor RangeTint(0.55f + 0.2f * Pulse, 0.75f + 0.2f * Pulse, 1.f, 1.f);
		auto Attr = [&](int32 Tile) -> uint8 { return G->TileAttr.IsValidIndex(Tile * 4) ? G->TileAttr[Tile * 4] : 0; };
		auto TileX = [&](float X) { return MapX0 + (X - (float)Scroll.X) * TilePx; };
		auto TileY = [&](float Y) { return MapY0 + (Y - (float)Scroll.Y) * TilePx - Fx.ShakeY * UnitScale; };
		const FExeImage& Exe = G->Data.Exe;
		const float QuakeZoom = Fx.Quake < 0 ? 1.f : 128.f / Exe.S32(0x4420ae + Fx.Quake * 4), GroundPx = TilePx * QuakeZoom;
		const float QuakeX = Fx.Quake < 0 ? 0.f : Exe.S32(0x442096 + Fx.Quake * 4) / 128.f * UnitScale, QuakeY = Fx.Quake < 0 ? 0.f : Exe.S32(0x4420a2 + Fx.Quake * 4) / 128.f * UnitScale;
		constexpr float MidX = MapX0 + MapWinW * 0.5f, MidY = MapY0 + MapWinH * 0.5f;
		const float QuakeHalf = QuakeZoom == 1.f ? 0.f : 0.5f * UnitScale;   // it reads the left upper corner of every pixel, not its centre
		auto GroundX = [&](float X) { return MidX + (TileX(X) - MidX - QuakeX) * QuakeZoom + QuakeHalf; };
		auto GroundY = [&](float Y) { return MidY + (TileY(Y) - MidY - QuakeY) * QuakeZoom + QuakeHalf; };

		Scr.Fill(MapX0, MapY0, MapWinW, MapWinH, FLinearColor::Black);
		Scr.PushClip(MapX0, MapY0, MapWinW, MapWinH);
		const int32 VisCols = FMath::CeilToInt(MapWinW / TilePx) + 2;
		const int32 VisRows = FMath::CeilToInt(MapWinH / TilePx) + 2;
		const int32 X0 = FMath::Max(0, FMath::FloorToInt(Scroll.X) - 1), Y0 = FMath::Max(0, FMath::FloorToInt(Scroll.Y) - 1);
		const int32 X1 = FMath::Min(G->MapW - 1, X0 + VisCols), Y1 = FMath::Min(G->MapH - 1, Y0 + VisRows);

		auto Behind = [&](int32 Remap, int32 Row0, int32 Row1)   // Remap = colour table of lit cells
		{
			auto Put = [&](int32 Entry, float X, float Y)
			{
				const FFD2Sprite Sp = A.Other(Entry, -1, 0, true, false, Remap);
				Scr.Stretch(Sp, TileX((float)Scroll.X) + X, TileY((float)Scroll.Y) + Y, Sp.W, Sp.H);
			};
			switch (Fx.Quake < 0 ? G->BackStage : -1)   // black while the earth shakes
			{
			case 0x09: case 0x18: case 0x19: case 0x1c: case 0x1d:
			{
				FFD2Sprite Sp = A.Other(G->BackStage < 0x1c ? 0x0f : 0x37, -1, 0, true, false, Remap);
				if (G->BackStage >= 0x1c && !Sp.bReplaced && Remap < 0) Sp = A.Other(0x37, -1, WaterPal);   // the storm has one of the water's colours
				if (!Sp.IsValid()) break;
				const FPaintGeometry Geo = Scr.Geo.ToPaintGeometry();
				TArray<FSlateVertex> V;
				TArray<SlateIndex> Order;
				for (int32 Y = Row0; Y < Row1; ++Y)
				{
					const SlateIndex N = (SlateIndex)V.Num();
					for (const FIntPoint P : { FIntPoint(0, 0), FIntPoint(312, 0), FIntPoint(0, 1), FIntPoint(312, 1) })
					{
						const float Aside = Exe.U8(0x4487c8 + (G->Wave + Y + (Sp.bReplaced ? P.Y : 0)) % 16);
						V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(),
							FVector2f(Scr.Org + FVector2D(GroundX((float)Scroll.X + P.X / TilePx), GroundY((float)Scroll.Y + (Y + P.Y) / TilePx)) * Scr.Px),
							FVector2f((P.X + Aside) / Sp.W, (Y + P.Y) / Sp.H), FColor::White));
					}
					Order.Append({ N, SlateIndex(N + 1), SlateIndex(N + 2), SlateIndex(N + 2), SlateIndex(N + 1), SlateIndex(N + 3) });
				}
				FSlateDrawElement::MakeCustomVerts(Scr.Out, ++Scr.Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Sp.Brush), V, Order, nullptr, 0, 0);
				break;
			}
			case 0x11: case 0x15: case 0x16: case 0x1b:
			{
				const int32 Top = G->BackStage == 0x11 ? 0x10 : G->BackStage == 0x15 ? 0x23 : G->BackStage == 0x16 ? 0x28 : 0x2e;
				const float X = -FMath::FloorToFloat(Scroll.X * 3 + 1e-3), Y = -FMath::FloorToFloat(Scroll.Y * 2 + 1e-3);
				Put(Top, X, Y);
				Put(Top + 1, X, Y + A.Other(Top).H);
				break;
			}
			case 0x17:
				Put(0x2a, 0, G->BackAt);
				Put(0x2a, 0, G->BackAt - 192);
				break;
			}
		};
		Behind(-1, 0, 192);

		// Remake: a painted picture of the whole stage replaces the ground tiles. Cells whose tile an event changed
		// (compared with the FDFIELD entry the map was loaded from) have a painted piece of their own, else the tileset is drawn on top of it.
		const int32 PicStage = G->MapEntry / 3;
		const FFD2Sprite Pic = G->MapEntry >= 0 ? A.StagePicture(PicStage) : FFD2Sprite();
		static TMap<int32, TArray<uint8>> OrigMaps;
		const TArray<uint8>* Orig = nullptr;
		if (Pic.IsValid())
		{
			if (!OrigMaps.Contains(G->MapEntry)) OrigMaps.Add(G->MapEntry, G->Data.Field.Entry(G->MapEntry));
			Orig = &OrigMaps[G->MapEntry];
			Scr.Stretch(Pic, GroundX(0), GroundY(0), G->MapW * GroundPx, G->MapH * GroundPx);

			// Where the original moves the colours of its water on, the painted sea sways a little and light runs over it: the picture once
			// more as a mesh of quarter tiles whose texture coordinates move, on land not at all.
			static TMap<int32, TArray<float>> Seas;
			const int32 QW = G->MapW * 4, QH = G->MapH * 4;
			TArray<float>* Sea = Seas.Find(G->MapEntry);
			if (!Sea)
			{
				Sea = &Seas.Add(G->MapEntry);
				Sea->SetNumZeroed((QW + 1) * (QH + 1));
				auto Share = [&](int32 X, int32 Y)
				{
					X = FMath::Clamp(X, 0, QW - 1);
					Y = FMath::Clamp(Y, 0, QH - 1);
					const int32 I = 4 + (Y / 4 * G->MapW + X / 4) * 4;
					return Orig->IsValidIndex(I + 1) ? A.Water(G->TileSet, ((*Orig)[I] | ((*Orig)[I + 1] << 8)) & 0x3ff, X % 4, Y % 4) : 0.f;
				};
				for (int32 Y = 0; Y <= QH; ++Y)
					for (int32 X = 0; X <= QW; ++X)
					{
						const float S[] = { Share(X - 1, Y - 1), Share(X, Y - 1), Share(X - 1, Y), Share(X, Y) };
						// planks, stone rims and shores stand still; chapter 1 and the opening keep the shore the user has confirmed
						(*Sea)[Y * (QW + 1) + X] = PicStage > 0 && PicStage < 31 ? float(FMath::Min(FMath::Min(S[0], S[1]), FMath::Min(S[2], S[3])) > 0.99f) : (S[0] + S[1] + S[2] + S[3]) / 4;
					}
			}
			const FPaintGeometry Geo = Scr.Geo.ToPaintGeometry();
			TArray<FSlateVertex> V;
			TArray<SlateIndex> Order;
			auto At = [&](int32 X, int32 Y) { return (*Sea)[Y * (QW + 1) + X]; };
			auto Corner = [&](int32 X, int32 Y)
			{
				const float W = At(X, Y), QX = X / 4.f, QY = Y / 4.f, T = (float)FMath::Fmod(Now, 3600.0);
				const float DX = SeaSway * W * FMath::Sin(T * 1.8f + QX * 3.1f + QY * 1.7f), DY = SeaSway * W * FMath::Sin(T * 1.45f - QX * 1.9f + QY * 3.4f);
				const uint8 L = (uint8)(255.f - SeaLight * W * (0.5f + 0.5f * FMath::Sin(T * 3.57f + QX * 2.3f + 2.f * FMath::Sin(QY * 1.3f + QX * 0.7f))));   // once round in 32 ticks
				V.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Geo.GetAccumulatedRenderTransform(), FVector2f(Scr.Org + FVector2D(GroundX(QX), GroundY(QY)) * Scr.Px),
					FVector2f((QX + DX) / G->MapW, (QY + DY) / G->MapH), FColor(L, L, L, 255)));
			};
			for (int32 Y = Y0 * 4; Y < (Y1 + 1) * 4; ++Y)
			{
				for (int32 X = X0 * 4; X < (X1 + 1) * 4; ++X)
				{
					if (At(X, Y) + At(X + 1, Y) + At(X, Y + 1) + At(X + 1, Y + 1) <= 0.f) continue;
					const SlateIndex N = (SlateIndex)V.Num();
					Corner(X, Y); Corner(X + 1, Y); Corner(X, Y + 1); Corner(X + 1, Y + 1);
					Order.Append({ N, N + 1, N + 2, N + 2, N + 1, N + 3 });
				}
			}
			if (V.Num()) FSlateDrawElement::MakeCustomVerts(Scr.Out, ++Scr.Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*Pic.Brush), V, Order, nullptr, 0, 0);
		}
		auto Changed = [&](int32 X, int32 Y, int32 Tile)
		{
			const int32 I = 4 + (Y * G->MapW + X) * 4;
			return !Orig || !Orig->IsValidIndex(I + 1) || ((((*Orig)[I] | ((*Orig)[I + 1] << 8)) & 0x3ff) != Tile);
		};
		const FLinearColor RangeFill(0.55f, 0.8f, 1.f, G->FieldCursorPhase >= 0 ? 0.32f * (1.f - Phase / 9.f) : 0.18f + 0.14f * Pulse);

		// ground
		for (int32 Y = Y0; Y <= Y1; ++Y)
		{
			for (int32 X = X0; X <= X1; ++X)
			{
				const uint8* C = G->Cell(X, Y);
				const int32 Still = (C[0] | (C[1] << 8)) & 0x3ff;
				const uint8 B = Attr(Still);
				int32 Tile = Still;                                    // the one that a moving tile shows now
				if (Fx.Quake >= 0) {}
				else if (B & 8) Tile += Toggle * 2;
				else if (B & 0x10) Tile += Slow / 2;
				else if (B & 4) Tile += Toggle;
				const bool bChanged = !Pic.IsValid() || Changed(X, Y, Still);
				const FFD2Sprite Piece = Pic.IsValid() ? A.StagePicture(PicStage, X, Y, bChanged ? Still : Tile) : FFD2Sprite();
				Scr.Stretch(Piece, GroundX(X), GroundY(Y), GroundPx, GroundPx);
				if (!bChanged || Piece.IsValid())
				{
					if (C[3] != 0xff) Scr.Fill(GroundX(X), GroundY(Y), GroundPx, GroundPx, RangeFill);
					continue;
				}
				const bool bRange = C[3] != 0xff;
				const FFD2Sprite S = A.Tile(G->TileSet, Tile, bRange ? RangeRemap : -1, WaterPal);
				const FLinearColor Tint = bRange && S.bReplaced ? RangeTint : FLinearColor::White;
				if (!S.Brush) continue;
				if (bRange)
				{
					const int32 Row = FMath::FloorToInt((Y - Scroll.Y) * TilePx);
					Scr.PushClip(TileX(X), TileY(Y), TilePx, TilePx);
					Behind(RangeRemap, FMath::Clamp(Row, 0, 192), FMath::Clamp(Row + FMath::CeilToInt(TilePx) + 1, 0, 192));
					Scr.PopClip();
				}
				FSlateDrawElement::MakeBox(Scr.Out, ++Scr.Layer, Scr.Rect(GroundX(X), GroundY(Y), GroundPx, GroundPx), S.Brush, ESlateDrawEffect::None, Tint);
			}
		}

		if (Pic.IsValid()) PaintLoops(Scr, G, A, GroundX(0), GroundY(0), GroundPx, FIntRect(X0, Y0, X1 + 1, Y1 + 1));

		// units: all of them, then once more the parts of tiles that lie over somebody who does not fly
		// Remake option (-FD2UnitScale= / [FD2] UnitScale): map tiles, units, and cursor scale together so 2.0x units do not overlap adjacent tiles.
		const float IconDrop = GetIconDrop() * UnitScale;
		auto DrawIcon = [&](const FFD2Sprite& Sp, float PX, float PY) { DrawFigure(Scr, Sp, PX, PY, UnitScale); };
		auto DrawFx = [&](const FUnit& W, int32 Before)   // the effect picture on a unit (those of arrival and death are three tiles wide)
		{
			const FFD2Sprite Sp = A.Other(Fx.Bank, Fx.Picture - Before);
			Scr.Stretch(Sp, TileX(W.X - (Fx.Bank == 6 ? 0 : 1)), TileY(W.Y) - Fx.Lift * UnitScale + IconDrop, Sp.W * UnitScale, Sp.H * UnitScale);
		};
		auto DrawUnits = [&]()
		{
			struct FDraw { float PX, PY; int32 I, Frame; };
			TArray<FDraw> List;
			for (int32 I = 0; I < G->Drawn.Num(); ++I)
			{
				const FUnit& W = G->Drawn[I];
				if ((W.Flags & UF_Gone) || (I >= Fx.NewFrom && Fx.NewLift < 0)) continue;
				float PX = TileX(W.X), PY = TileY(W.Y) - (6 + (I >= Fx.NewFrom ? Fx.NewLift : 0) + (Fx.Hopping.Contains((uint8)I) ? 12 : 0)) * UnitScale + IconDrop;
				const float St = W.Step * 4.f * UnitScale;
				switch (W.Dir) { case Dir_Down: PY += St; break; case Dir_Left: PX -= St; break; case Dir_Up: PY -= St; break; default: PX += St; break; }
				int32 Frame = W.Step != 0 ? G->FrameA : Slow;
				if (Frame == 3) Frame = 1;
				if (W.Status[4]) { Frame = 0; PX += Fx.bInstead ? 0 : G->Shiver * UnitScale; }   // paralysed: shivers on the first frame, not while others are skeletons
				List.Add({ PX, PY, I, Frame });
			}
			if (A.HasArt()) List.StableSort([](const FDraw& A, const FDraw& B) { return A.PY < B.PY; });   // the original draws them in the order of their numbers
			for (const FDraw& D : List)
			{
				const FUnit& W = G->Drawn[D.I];
				if (Fx.bInstead)
				{
					if (Fx.Targets.Contains((uint8)D.I)) DrawFx(W, 0);
					else DrawIcon(A.Icon(W.Figure(), 0, FMath::Min(Slow, 2), false), D.PX, D.PY);
					continue;
				}
				const FFD2Sprite Sp = A.Icon(W.Figure(), W.Dir, D.Frame, (W.Flags & UF_Acted) != 0);
				if (D.I != Fx.CutUnit) { DrawIcon(Sp, D.PX, D.PY); continue; }
				const float Cut = Fx.CutRows * UnitScale;   // teleport: the rows above the cut are the new picture
				Scr.PushClip(D.PX - TilePx, Fx.bCutIn ? D.PY - TilePx : D.PY + Cut, TilePx * 3.f, Fx.bCutIn ? TilePx + Cut : TilePx * 2.f);
				DrawIcon(Sp, D.PX, D.PY);
				Scr.PopClip();
			}
		};

		const float LightX = TileX(Fx.LightX / BaseTilePx), LightY = TileY(Fx.LightY / BaseTilePx) + IconDrop;
		const float LightW = (Fx.LightR * (Fx.Beam >= 0 ? 1.6f : 1.2f) - 0.5f) * UnitScale, LightH = Fx.LightR * UnitScale;   // the original drops the fraction
		const float BeamY = MapY0 + FMath::FloorToFloat((LightY - MapY0) / 5.f) * FMath::Max(Fx.Beam, 0);
		const FLinearColor LightColor = FLinearColor::FromSRGBColor(LightWash[FMath::Clamp(Fx.Light, 0, 10)]);
		auto DrawLight = [&](float FromY)
		{
			Scr.PushClip(MapX0, FromY, MapWinW, MapY0 + MapWinH - FromY);
			Scr.Stretch(A.Disc(), LightX - LightW, LightY + 0.5f * UnitScale - LightH, LightW * 2.f, LightH * 2.f, LightColor);
			Scr.PopClip();
		};
		if (Fx.Seal >= 0)
		{
			const FFD2Sprite Sp = A.Other(6, Fx.Seal);
			Scr.Stretch(Sp, TileX(Fx.SealX), TileY(Fx.SealY) + UnitScale + IconDrop, Sp.W * UnitScale, Sp.H * UnitScale);
		}
		if (Fx.Light >= 0) DrawLight(BeamY);
		// a shadow under every unit, fixed to the ground so it does not move with the walk frames; it follows the unit while it steps between tiles
		for (int32 I = 0; I < G->Drawn.Num(); ++I)
		{
			const FUnit& W = G->Drawn[I];
			if ((W.Flags & UF_Gone) || (I >= Fx.NewFrom && Fx.NewLift < 0) || (I == Fx.CutUnit && Fx.bCutIn)) continue;
			float CX = TileX(W.X) + TilePx * 0.5f, CY = TileY(W.Y) + TilePx * 0.71f + IconDrop;
			const float St = W.Step * 4.f * UnitScale;
			switch (W.Dir) { case Dir_Down: CY += St; break; case Dir_Left: CX -= St; break; case Dir_Up: CY -= St; break; default: CX += St; break; }
			DrawShadow(Scr, A, CX, CY, TilePx, G->IsFlying(I));
		}
		// cursor shapes (FDOTHER[1]), scaled alongside the map tiles; as in the original they lie under the figures
		auto Shape = [&](int32 DX, int32 DY, int32 Index)
		{
			const FFD2Sprite CS = A.CursorShape(Index);
			Scr.Stretch(CS, TileX(G->CurX + DX), TileY(G->CurY + DY), CS.W * UnitScale, CS.H * UnitScale);
		};
		switch (Fx.Layers > 1 ? G->UI.Cursor : 0)
		{
		case 1: Shape(0, 0, 0); break;
		case 2: Shape(0, 0, 1); break;
		case 3:
			Shape(0, 0, 0xe); Shape(0, -1, 2); Shape(-1, 0, 3); Shape(1, 0, 4); Shape(0, 1, 5);
			break;
		case 4:
			Shape(0, 0, 1); Shape(0, -2, 2); Shape(-2, 0, 3); Shape(2, 0, 4); Shape(0, 2, 5);
			Shape(-1, -1, 6); Shape(1, -1, 7); Shape(-1, 1, 8); Shape(1, 1, 9);
			Shape(0, -1, 10); Shape(-1, 0, 0xb); Shape(1, 0, 0xc); Shape(0, 1, 0xd);
			break;
		case 5:
			Shape(0, 0, 1); Shape(0, -3, 2); Shape(-3, 0, 3); Shape(3, 0, 4); Shape(0, 3, 5);
			Shape(-1, -2, 6); Shape(-2, -1, 6); Shape(1, -2, 7); Shape(2, -1, 7);
			Shape(-1, 2, 8); Shape(-2, 1, 8); Shape(1, 2, 9); Shape(2, 1, 9);
			Shape(0, -2, 10); Shape(-2, 0, 0xb); Shape(2, 0, 0xc); Shape(0, 2, 0xd);
			Shape(-1, -1, 0xf); Shape(1, -1, 0x10); Shape(-1, 1, 0x11); Shape(1, 1, 0x12);
			break;
		default: break;
		}
		DrawUnits();
		TSet<FIntPoint> Over;
		for (int32 I = 0; I < G->Drawn.Num() && Fx.Layers > 0; ++I)
		{
			const FUnit& W = G->Drawn[I];
			if ((W.Flags & UF_Gone) || G->IsFlying(I)) continue;
			const int32 X = W.X, Y = W.Y;
			Over.Append({ { X, Y }, { X, Y - 1 } });
			if (W.Step == 0) continue;
			if (W.Dir == Dir_Down) Over.Add({ X, Y + 1 });
			else if (W.Dir == Dir_Up) Over.Add({ X, Y - 2 });
			else Over.Append({ { X + (W.Dir == Dir_Left ? -1 : 1), Y }, { X + (W.Dir == Dir_Left ? -1 : 1), Y - 1 } });
		}
		for (const FIntPoint& P : Over)
		{
			if (P.X < X0 || P.X > X1 || P.Y < Y0 || P.Y > Y1) continue;
			const uint8* C = G->Cell(P.X, P.Y);
			const int32 Tile = (C[0] | (C[1] << 8)) & 0x3ff;
			const uint8 B = Attr(Tile);
			if (!(B & 0x80)) continue;
			const bool bRange = C[3] != 0xff;
			const int32 Cover = Tile + 1 + (B & 8 ? Toggle * 2 : 0);
			if (Pic.IsValid())
			{
				Scr.Stretch(A.StagePicture(PicStage, P.X, P.Y, Cover), TileX(P.X), TileY(P.Y), TilePx, TilePx);
				if (bRange) Scr.Stretch(A.StagePicture(PicStage, P.X, P.Y, Cover, true), TileX(P.X), TileY(P.Y), TilePx, TilePx, RangeFill);   // lit like the ground
				Scr.PushClip(TileX(P.X), TileY(P.Y), TilePx, TilePx);
				PaintLoops(Scr, G, A, TileX(0), TileY(0), TilePx, FIntRect(P.X, P.Y, P.X + 1, P.Y + 1));
				Scr.PopClip();
				if (!Changed(P.X, P.Y, Tile)) continue;
			}
			const FFD2Sprite S = A.Tile(G->TileSet, Cover, bRange ? RangeRemap : -1, WaterPal);
			const FLinearColor Tint = bRange && S.bReplaced ? RangeTint : FLinearColor::White;
			if (!S.Brush) continue;
			FSlateDrawElement::MakeBox(Scr.Out, ++Scr.Layer, Scr.Rect(TileX(P.X), TileY(P.Y), TilePx, TilePx), S.Brush, ESlateDrawEffect::None, Tint);
		}

		if (Fx.Layers > 1)
		{
			// a larger map puts the cell of the cursor elsewhere in the window: the panel goes to the other side when it would cover it
			FUiLayer Panel = G->UI.Panel;
			const FVector2D Cell = CursorCell(G, Scroll);
			if (UnitScale != 1.f && Cell.Y + TilePx > 161 && (G->PanelX > 1 ? Cell.X + TilePx > 246 : Cell.X < 75)) Panel.X = G->PanelX > 1 ? -241 : 241;
			PlayLayer(Scr, Panel, G, A, Scroll);
		}

		// over all of it: the beam, then effect pictures and colours on their targets, then digits
		if (Fx.Light >= 0 && Fx.Beam >= 0)
		{
			DrawLight(LightY);
			Scr.Fill(LightX - LightW, BeamY, LightW * 2.f, LightY - BeamY, LightColor);
		}
		for (const FMapHpFrame& H : Fx.Hp)
		{
			if (H.Unit < 0) continue;
			const FFD2Sprite Sp = A.Other(6, Fx.HpPicture);
			// as large as the other panels at every map scale (twice as large it covers the unit), inside the window
			const float X = TileX(G->U[H.Unit].X) + H.DX + (H.DX > 0 ? 24.f * (UnitScale - 1.f) : 0.f);
			const float Y = TileY(G->U[H.Unit].Y) + H.DY * (H.DY > 0 ? UnitScale : 1.f) + IconDrop;
			const float PX = FMath::Clamp(X, MapX0, MapX0 + MapWinW - 82.f), PY = FMath::Clamp(Y, MapY0, MapY0 + MapWinH - 17.f);
			Scr.Stretch(Sp, PX, PY, Sp.W, Sp.H);
			auto Bar = [&](int32 Glyph, int32 From, int32 To)
			{
				if (To > From) Scr.Stretch(A.Other(5, Glyph), PX + 7 + From, PY + 6, To - From, 5);
			};
			if (H.Width == 0) continue;
			Bar(0x17, 0, 1);
			Bar(0x18, 1, H.Width);
			Bar(0x19, H.Width, H.Width + 1);
			Bar(0x1d, H.Width + 1, 70);
			if (H.Width < 70) Bar(0x1e, 70, 71);
		}
		for (const uint8 I : Fx.Targets)
		{
			const FUnit& W = G->Drawn[I];
			const int32 Cell = Fx.bTurned ? W.Dir * 3 + (Slow == 3 ? 1 : Slow) : FMath::Min(Slow, 2);
			if (Fx.Paint != -1) DrawIcon(Fx.Paint == -2 ? A.Icon(W.Figure(), W.Dir, Cell % 3, false) : A.IconPaint(W.Figure(), Cell, Fx.Paint), TileX(W.X), TileY(W.Y) - 6.f * UnitScale + IconDrop);
			if (Fx.Picture >= 0 && !Fx.bInstead && Fx.Under == 0) DrawFx(W, 0);
		}
		for (int32 K = Fx.Under; K >= 0 && Fx.Under > 0; --K) for (const uint8 I : Fx.Targets) DrawFx(G->U[I], K);   // explosions grow over their first pictures
		if (Fx.Hop >= 0)
		{
			for (const FMapNumber& N : Fx.Numbers)
			{
				const FFD2Sprite Sp = A.Other(5, N.Glyph);
				const int32 DY = Exe.U8(0x44202c + N.Slot + Fx.Hop) - 3;
				Scr.Stretch(Sp, TileX(G->Drawn[N.Unit].X) + N.X * UnitScale, TileY(G->Drawn[N.Unit].Y) + DY * UnitScale + IconDrop, Sp.W * UnitScale, Sp.H * UnitScale);
			}
		}
		Scr.PopClip();
	}

	const FLinearColor TextCol(0.95f, 0.95f, 0.92f, 1.f);
	const FLinearColor Dim(0.55f, 0.55f, 0.6f, 1.f);
	const FLinearColor Gold(1.f, 0.85f, 0.3f, 1.f);

	// ------------------------------------------------------------------ FD2Ui.h
	// Rectangles out of one texture, drawn together
	struct FQuads
	{
		const FScreen& Scr;
		TArray<FSlateVertex> V;
		TArray<SlateIndex> Order;

		void Add(float X, float Y, float W, float H, float U0, float V0, float U1, float V1)
		{
			const FSlateRenderTransform T = Scr.Geo.ToPaintGeometry().GetAccumulatedRenderTransform();
			const SlateIndex N = (SlateIndex)V.Num();
			for (int32 K = 0; K < 4; ++K)
			{
				const FVector2D At = Scr.Org + FVector2D(X + (K & 1) * W, Y + (K >> 1) * H) * Scr.Px;
				V.Add(FSlateVertex::Make<ESlateVertexRounding::Enabled>(T, FVector2f(At), FVector2f(K & 1 ? U1 : U0, K >> 1 ? V1 : V0), FColor::White));
			}
			Order.Append({ N, N + 1, N + 2, N + 2, N + 1, N + 3 });
		}
		void Colour(float X, float Y, float W, float H, int32 C) { Add(X, Y, W, H, (C + 0.5f) / 256, 0.5f, (C + 0.5f) / 256, 0.5f); }   // with FFD2Assets::Colours
		void Draw(const FFD2Sprite& S) const
		{
			if (S.Brush && V.Num()) FSlateDrawElement::MakeCustomVerts(Scr.Out, ++Scr.Layer, FSlateApplication::Get().GetRenderer()->GetResourceHandle(*S.Brush), V, Order, nullptr, 0, 0);
		}
	};

	// Remake: the moving pictures of a painted map that touch Cells; X, Y = where the map begins
	void PaintLoops(const FScreen& Scr, FGame* G, FFD2Assets& A, float X, float Y, float CellPx, const FIntRect& Cells)
	{
		for (const FFD2StageLoop& L : A.StageLoops(G->MapEntry / 3))
		{
			if (L.X >= Cells.Max.X || L.Y >= Cells.Max.Y || L.X + L.W <= Cells.Min.X || L.Y + L.H <= Cells.Min.Y) continue;
			if (L.CellX >= G->MapW || L.CellY >= G->MapH || G->CellInfo(L.CellX, L.CellY).Tile != L.Tile) continue;
			const int32 F = (int32)((int64)(FPlatformTime::Seconds() * L.Fps) % L.Frames + L.First) % L.Frames;
			const float U = 1.f / L.Cols, V = 1.f / FMath::DivideAndRoundUp(L.Frames, L.Cols), U0 = F % L.Cols * U, V0 = F / L.Cols * V;
			FQuads Q{ Scr };
			Q.Add(X + L.X * CellPx, Y + L.Y * CellPx, L.W * CellPx, L.H * CellPx, L.bTurned ? U0 + U : U0, V0, L.bTurned ? U0 : U0 + U, V0 + V);
			Q.Draw(L.Sheet);
		}
	}

	void WriteText(const FScreen& Scr, FFD2Assets& A, const FData& Data, const FString& S, float X, float Y, int32 Colour, int32 Back = 0, int32 MaxW = 0, float Size = 1.f)
	{
		FQuads Q{ Scr };
		const int32 Full = Data.TextWidth(S);
		const float K = MaxW > 0 && Full > MaxW ? (float)MaxW / Full : Size;
		for (const TCHAR C : S)
		{
			int32 W = 0;
			const uint8* Rows = Data.Glyph(C, W);
			if (Back) Q.Colour(X, Y, W * K, 16 * Size, Back);
			auto Letter = [&](int32 DX, int32 DY, int32 Col)
			{
				for (int32 J = 0; J < 16; ++J)
				{
					const int32 Bits = Rows[J * 2] << 8 | Rows[J * 2 + 1];
					for (int32 I = 0; I < W; ++I)
					{
						const int32 From = I;
						while (I < W && (Bits & (0x8000 >> I))) ++I;
						if (I > From) Q.Colour(X + (From + DX) * K, Y + (J + DY) * Size, (I - From) * K, Size, Col);
					}
				}
			};
			Letter(-1, 1, 0x4c);
			Letter(0, 1, 0x4c);
			Letter(0, 0, Colour);
			X += W * K;
		}
		Q.Draw(A.Colours());
	}

	// The same in the new design: the letters of a font file, each in the middle of the cell it has in the original, so all of them stand where they
	// stood. No cell is filled, the panel shows behind them.
	void WriteSmooth(const FScreen& Scr, FFD2Assets& A, const FData& Data, const FUiItem& I, float X, float Y)
	{
		const float Size = I.Size / 6.f;
		const int32 Full = Data.TextWidth(I.S);
		const float K = I.W > 0 && Full > I.W ? (float)I.W / Full : Size;
		const FSlateFontInfo Font(A.UiFont(), 15.2f * Size * Scr.Px * 0.75f);
		const TSharedRef<FSlateFontMeasure> M = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const float High = M->GetMaxCharacterHeight(Font) / Scr.Px, Top = Y + 7.4f * Size - High * 0.5f;
		const FColor Ink = I.Colour == 0xc9 ? FColor(255, 233, 160) : I.Colour == 0xa9 ? FColor(232, 190, 104) : I.B ? FColor(243, 237, 222) : FColor(205, 211, 224);
		auto Pass = [&](float DX, float DY, const FLinearColor& C)
		{
			++Scr.Layer;
			float At = X;
			for (const TCHAR T : I.S)
			{
				int32 W = 0;
				if (!Data.Glyph(T, W)) continue;
				const FString One = Data.Plain(T);
				const float Need = M->Measure(One, Font).X / Scr.Px * (K / Size), Fit = FMath::Min(1.f, W * K / FMath::Max(Need, 1.f)), Wide = Need * Fit;   // none leaves its cell
				if (T != TEXT(' ') && T != 0x3000)
					FSlateDrawElement::MakeText(Scr.Out, Scr.Layer, Scr.Geo.ToPaintGeometry(FVector2D(W * 2, High) * Scr.Px, FSlateLayoutTransform(Scr.Org + FVector2D(At + (W * K - Wide) * 0.5f + DX, Top + DY) * Scr.Px),
						FSlateRenderTransform(FScale2D(K / Size * Fit, 1.f)), FVector2D::ZeroVector), One, Font, ESlateDrawEffect::None, C);
				At += W * K;
			}
		};
		if (I.Size < 6) for (const FVector2D& D : { FVector2D(-0.6, 0), FVector2D(0.6, 0), FVector2D(0, -0.6) }) Pass(D.X, D.Y, FLinearColor(0.f, 0.f, 0.f, 0.85f));   // in the ending, over a picture
		Pass(0.35f, 0.6f, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		Pass(0.f, 0.f, FLinearColor(Ink));
	}

	// left upper corner of the cell of the cursor
	FVector2D CursorCell(const FGame* G, const FVector2D& Scroll)
	{
		return FVector2D(MapX0, MapY0) + (FVector2D(G->CurX, G->CurY) - Scroll) * BaseTilePx * GetMapScale();
	}

	void PlayLayer(const FScreen& Scr, const FUiLayer& L, FGame* G, FFD2Assets& A, const FVector2D& Scroll)
	{
		const FVector2D Cell = CursorCell(G, Scroll), O = L.Origin(Cell);
		const float Scale = GetMapScale(), K = L.bOnMap ? Scale : 1.f;
		const int32 Idle = G->FrameB == 3 ? 1 : G->FrameB, PicStage = G->MapEntry / 3;
		const FFD2Sprite Stage = G->MapEntry >= 0 ? A.StagePicture(PicStage) : FFD2Sprite();
		// a painted room shows who keeps it: the small pictures of the original over it stay away until they are painted too
		const bool bPainted = G->UI.Layers.IsValidIndex(G->RoomLayer) && &L == &G->UI.Layers[G->RoomLayer] && A.Other(G->RoomBank, 0).bReplaced;
		const bool bNew = A.UiFont().IsValid();
		Scr.PushClip(L.Clip.Min.X, L.Clip.Min.Y, L.Clip.Width(), L.Clip.Height());
		for (const FUiItem& I : L.Items)
		{
			if (I.Only == (bNew ? 1 : 2)) continue;
			const float X = O.X + I.X * K, Y = O.Y + I.Y * K;
			switch (I.Kind)
			{
			case FUiItem::Box:
				if (const FFD2Sprite S = A.Ui(FString::Printf(TEXT("box_%dx%d"), I.W, I.H)); S.IsValid()) Scr.Stretch(S, X, Y, I.W * 16 + 6, I.H * 16 + 6);
				else PlayLayer(Scr, L.Pieces(I), G, A, Scroll);
				break;
			case FUiItem::Pic:
			{
				const FFD2Sprite S = A.Other(I.A, I.B, 0, true, I.bClear);
				if (bPainted && !S.bReplaced) break;
				if (I.H) Scr.PushClip(X, Y, S.W, I.H);
				Scr.Stretch(S, X, Y - I.Row, S.W * FMath::Max(I.W, 1) * K, S.H * K);
				if (I.H) Scr.PopClip();
				if (bNew && I.Thing >= 0) Scr.Stretch(A.Ui(FString::Printf(TEXT("item_%02x"), I.Thing)), X, Y, S.W, S.H);   // on its tile
				break;
			}
			case FUiItem::Face:
			{
				const FFD2Sprite S = A.Portrait(I.A, I.B, I.bMirror);
				if (!bPainted || S.bReplaced) Scr.Sprite(S, X, Y);
				break;
			}
			case FUiItem::Unit:
			{
				const FFD2Sprite S = A.Icon(I.A, 0, I.B ? I.B - 1 : Idle, I.bGrey);
				if (I.bShadow) DrawCast(Scr, A, S, X, Y);
				DrawFigure(Scr, S, X, Y, 1.f);
				break;
			}
			case FUiItem::Figure:
			{
				const FUnit& W = G->U[I.A];
				DrawFigure(Scr, A.Icon(W.Figure(), W.Dir, W.Status[4] ? 0 : Idle, (W.Flags & UF_Acted) != 0), Cell.X + (W.X - G->CurX) * BaseTilePx * Scale,
					Cell.Y + ((W.Y - G->CurY) * BaseTilePx - 6 + GetIconDrop()) * Scale, Scale);
				break;
			}
			case FUiItem::Ground:
			{
				const int32 Tile = G->CellInfo(I.A, I.B).Tile;
				if (Stage.IsValid())
				{
					FQuads Q{ Scr };
					Q.Add(X, Y, BaseTilePx, BaseTilePx, (float)I.A / G->MapW, (float)I.B / G->MapH, (I.A + 1.f) / G->MapW, (I.B + 1.f) / G->MapH);
					Q.Draw(Stage);
				}
				Scr.Stretch(Stage.IsValid() ? A.StagePicture(PicStage, I.A, I.B, Tile) : A.Tile(G->TileSet, Tile, -1, WaterPalette(G)), X, Y, BaseTilePx, BaseTilePx);   // over a painted map only what differs: a chest on a grating
				if (Stage.IsValid())
				{
					Scr.PushClip(X, Y, BaseTilePx, BaseTilePx);
					PaintLoops(Scr, G, A, X - I.A * BaseTilePx, Y - I.B * BaseTilePx, BaseTilePx, FIntRect(I.A, I.B, I.A + 1, I.B + 1));
					Scr.PopClip();
				}
				break;
			}
			case FUiItem::Fill:
			{
				// what is written under the four icons of a room: the new design covers it with a dark plate
				if (const FFD2Sprite S = bNew && I.Colour == 0x4a ? A.Ui(TEXT("tray")) : FFD2Sprite(); S.IsValid()) { Scr.Stretch(S, X, Y, I.W, I.H); break; }
				FQuads Q{ Scr };
				Q.Colour(X, Y, I.W, I.H, I.Colour);
				Q.Draw(A.Colours());
				break;
			}
			case FUiItem::Map:
			{
				const float T = 0xc00 / (float)I.A, MX = MapX0 + MapWinW * 0.5f - I.X / (float)I.A, MY = MapY0 + MapWinH * 0.5f - I.Y / (float)I.A;
				Scr.PushClip(MapX0, MapY0, MapWinW, MapWinH);
				Scr.Stretch(Stage, MX, MY, G->MapW * T, G->MapH * T);
				for (int32 C = 0; C < G->MapW * G->MapH; ++C)
				{
					const int32 TX = C % G->MapW, TY = C / G->MapW, Tile = G->CellInfo(TX, TY).Tile;
					Scr.Stretch(Stage.IsValid() ? A.StagePicture(PicStage, TX, TY, Tile) : A.Tile(G->TileSet, Tile, -1, WaterPalette(G)), MX + TX * T, MY + TY * T, T, T);
				}
				if (Stage.IsValid()) PaintLoops(Scr, G, A, MX, MY, T, FIntRect(0, 0, G->MapW, G->MapH));
				Scr.PopClip();
				break;
			}
			case FUiItem::Text:
				if (bNew)
				{
					// one light behind the whole chosen line, also when it has several texts
					auto Lit = [&](const FUiItem& T) { return T.Kind == FUiItem::Text && T.Colour == 0xc9 && T.Y == I.Y; };
					if (Lit(I) && (&I == L.Items.GetData() || !Lit(*(&I - 1))))
					{
						const FUiItem* E = &I;
						while (E + 1 != L.Items.GetData() + L.Items.Num() && Lit(E[1])) ++E;
						const float Full = G->Data.TextWidth(E->S) * E->Size / 6.f;
						Scr.Stretch(A.Ui(TEXT("select")), X - 4, Y, E->X - I.X + (E->W > 0 ? FMath::Min((float)E->W, Full) : Full) + 8, 16 * I.Size / 6.f);
					}
					WriteSmooth(Scr, A, G->Data, I, X, Y);
				}
				else WriteText(Scr, A, G->Data, I.S, X, Y, I.Colour, I.B, I.W, I.Size / 6.f);
				break;
			case FUiItem::Frame:
			case FUiItem::Battler:
			{
				const FFD2AnimSet* An = I.Kind == FUiItem::Frame ? A.Effect(I.A) : A.Figure(I.A);
				if (!An || !An->Frames.IsValidIndex(I.B)) break;
				const FFD2AnimFrame& F = An->Frames[I.B];
				Scr.Stretch(F.Sprite, X + F.X * K, Y + F.Y * K, F.Sprite.W * K, F.Sprite.H * K);
				break;
			}
			}
		}
		Scr.PopClip();
	}
}

void SFD2Overlay::Construct(const FArguments& InArgs)
{
	Director = InArgs._Director;
	MapPx = InArgs._MapPx;
}

static uint8 ScanOf(const FKey& K, uint8& Ascii)
{
	// keyboard: arrows / WASD / numpad move, Enter / Space confirm, Esc / X / Backspace cancel, Z next unit,
	// F3 language, Shift fast-forward.
	// gamepad: D-pad / left stick move, A confirm, B cancel, X = Space, Y = next unit, Start confirm,
	// Back language, RB / RT fast-forward (see OnKeyUp).
	Ascii = 0;
	if (K == EKeys::Up || K == EKeys::NumPadEight || K == EKeys::W || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_LeftStick_Up) return SC_Up;
	if (K == EKeys::Down || K == EKeys::NumPadTwo || K == EKeys::S || K == EKeys::Gamepad_DPad_Down || K == EKeys::Gamepad_LeftStick_Down) return SC_Down;
	if (K == EKeys::Left || K == EKeys::NumPadFour || K == EKeys::A || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_LeftStick_Left) return SC_Left;
	if (K == EKeys::Right || K == EKeys::NumPadSix || K == EKeys::D || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftStick_Right) return SC_Right;
	if (K == EKeys::Enter || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_Special_Right) { Ascii = '\r'; return SC_Enter; }
	if (K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Left) { Ascii = ' '; return SC_Space; }
	if (K == EKeys::Escape || K == EKeys::BackSpace || K == EKeys::Gamepad_FaceButton_Right) { Ascii = 27; return SC_Esc; }
	if (K == EKeys::Gamepad_FaceButton_Top) { Ascii = 'z'; return 0x2c; }
	if (K == EKeys::Gamepad_Special_Left) return 0xff;
	if (K == EKeys::F1) return SC_F1;
	if (K == EKeys::F2) return SC_F2;
	if (K == EKeys::Home) return SC_Home;
	if (K == EKeys::PageUp) return SC_PgUp;
	if (K == EKeys::Insert) return SC_Ins;
	if (K == EKeys::Delete) return SC_Del;
	if (K == EKeys::Z) { Ascii = 'z'; return 0x2c; }
	if (K == EKeys::X) { Ascii = 27; return SC_Esc; }
	if (K == EKeys::G) { Ascii = 'g'; return SC_G; }
	if (K == EKeys::F3) return 0xff;
	return 0;
}

FReply SFD2Overlay::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	AFD2Director* D = Director.Get();
	if (!D || !D->GetHost()) return FReply::Unhandled();
	if (D->GetHost()->IsAutomated()) return FReply::Handled(); // scripted run: ignore stray real input
	const FKey Key = InKeyEvent.GetKey();
	const bool bPlainKey = !InKeyEvent.IsShiftDown() && !InKeyEvent.IsControlDown() && !InKeyEvent.IsAltDown();   // with one of these F5, F9 and F10 are secret shops
	if (bPlainKey && D->GetDevMenu() && D->GetDevMenu()->OnKey(Key)) return FReply::Handled();
	if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Gamepad_RightTrigger) { bPadFast = true; return FReply::Handled(); }
	// map zoom: + / - on the main row or the numpad
	if (Key == EKeys::Equals || Key == EKeys::Add) { AFD2Director::StepMapScale(+1); return FReply::Handled(); }
	if (Key == EKeys::Hyphen || Key == EKeys::Subtract) { AFD2Director::StepMapScale(-1); return FReply::Handled(); }
	if (InKeyEvent.IsShiftDown() || InKeyEvent.IsControlDown() || InKeyEvent.IsAltDown())
	{
		// the way into the secret shops: F1 .. F10 with Shift, Ctrl or Alt, as DOS numbers them
		static const FKey Keys[] = { EKeys::F1, EKeys::F2, EKeys::F3, EKeys::F4, EKeys::F5, EKeys::F6, EKeys::F7, EKeys::F8, EKeys::F9, EKeys::F10 };
		const int32 N = MakeArrayView(Keys).Find(Key);
		if (N != INDEX_NONE)
		{
			D->GetHost()->PushKey((uint8)((InKeyEvent.IsShiftDown() ? 0x54 : InKeyEvent.IsControlDown() ? 0x5e : 0x68) + N), 0);
			return FReply::Handled();
		}
	}
	uint8 Ascii = 0;
	const uint8 Scan = ScanOf(Key, Ascii);
	if (Scan == 0)
	{
		// Remake (user 11/01 "키 바인딩 전혀 안돼있음"): in cut scenes (opening, title animation) every key counts, as in DOS,
		// where the "any key" polls saw any scan code; an unknown code that the game's menus ignore
		const FD2::FGame* G = D->GetHost()->Game();
		if (G && G->UI.Main == FD2::EPanel::Cinema && !Key.IsMouseButton() && !Key.IsModifierKey()) { D->GetHost()->PushKey(0xfe, 0); return FReply::Handled(); }
		return FReply::Unhandled();
	}
	if (Scan == 0xff) { D->GetHost()->CycleLanguage(); return FReply::Handled(); }
	D->GetHost()->PushKey(Scan, Ascii);
	return FReply::Handled();
}

FReply SFD2Overlay::OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Gamepad_RightTrigger) { bPadFast = false; return FReply::Handled(); }
	return FReply::Unhandled();
}

FReply SFD2Overlay::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// left click = confirm, right click = cancel
	AFD2Director* D = Director.Get();
	if (!D || !D->GetHost()) return FReply::Unhandled();
	if (D->GetHost()->IsAutomated()) return FReply::Handled();
	if (D->GetDevMenu() && D->GetDevMenu()->IsOpen()) return FReply::Handled();   // beside the menu
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton) D->GetHost()->PushKey(SC_Enter, '\r');
	else if (MouseEvent.GetEffectingButton() == EKeys::RightMouseButton) D->GetHost()->PushKey(SC_Esc, 27);
	return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
}

FReply SFD2Overlay::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	// wheel up = zoom in, wheel down = zoom out (1x / 1.5x / 2x)
	AFD2Director* D = Director.Get();
	if (!D || !D->GetHost()) return FReply::Unhandled();
	if (D->GetHost()->IsAutomated()) return FReply::Handled();
	if (MouseEvent.GetWheelDelta() != 0.f) AFD2Director::StepMapScale(MouseEvent.GetWheelDelta() > 0.f ? +1 : -1);
	return FReply::Handled();
}

int32 SFD2Overlay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	AFD2Director* D = Director.Get();
	const FVector2D Local = AllottedGeometry.GetLocalSize();
	const float S = FMath::Min(Local.X / 1280.f, Local.Y / 720.f);
	FPainter P{ OutDrawElements, AllottedGeometry, &White, LayerId + 1, S, Local, D && D->GetAssets() ? D->GetAssets()->UiFont() : nullptr };
	const float VW = Local.X / FMath::Max(S, 0.01f);
	const float VH = Local.Y / FMath::Max(S, 0.01f);
	FFD2Host* Host = D ? D->GetHost() : nullptr;
	FGame* G = Host ? Host->Game() : nullptr;
	if (!G)
	{
		P.Box(0, 0, VW, VH, FLinearColor(0, 0, 0, 1));
		const FString Msg = Host ? Host->LastError() : FString(TEXT("starting..."));
		P.Centered(TEXT("FD2 data not loaded / \uC6D0\uBCF8 \uB370\uC774\uD130 \uC5C6\uC74C"), VW * 0.5f, VH * 0.4f, 28, FLinearColor(1, 0.4f, 0.3f));
		P.Centered(Msg, VW * 0.5f, VH * 0.4f + 50, 16, TextCol);
		return LayerId + 10;
	}
	const FUIState& UI = G->UI;
	const ELang Lg = G->Data.Language();
	auto Loc = [&](EStr Id) { return Tr(Id, Lg); };
	const double Now = Host->Now();
	FFD2Assets* Gfx = D->GetAssets();
	const FVector2D Scroll = D->GetViewScroll();
	if (MapPx > 0.f)
	{
		const FScreen Map{ OutDrawElements, AllottedGeometry, &White, P.Layer, MapPx, FVector2D(0.5f - (MapX0 + 0.5f) * MapPx, 0.5f - (MapY0 + 0.5f) * MapPx) };
		if (Gfx && Gfx->IsReady()) PaintMap(Map, G, *Gfx, Scroll, Now);
		return P.Layer + 1;
	}
	const float Px = FMath::Min(Local.X / 320.f, Local.Y / 200.f);
	const FScreen Scr{ OutDrawElements, AllottedGeometry, &White, P.Layer, Px, FVector2D((Local.X - 320.f * Px) * 0.5f, (Local.Y - 200.f * Px) * 0.5f) };
	const bool bBoard = G->U == G->BattleUnits && UI.Main != EPanel::Title && UI.Main != EPanel::Battle && UI.Main != EPanel::Black && G->Map.Num() > 4;

	P.Box(0, 0, VW, VH, bBoard ? UI.MapFx.Back : FLinearColor::Black);
	if (bBoard && Gfx && Gfx->IsReady()) PaintMap(Scr, G, *Gfx, Scroll, Now);

	auto Digits = [&](int32 V, int32 N, float X, float Y, int32 Base)
	{
		V = FMath::Max(0, V);
		if (N == 3 && V > 999) { Scr.Sprite(Gfx->Other(5, Base + 10), X, Y); return; }
		if (N == 2 && V > 99) { Scr.Sprite(Gfx->Other(5, 0x5d), X, Y); return; }
		const FString T = N == 2 ? FString::Printf(TEXT("%02d"), V) : FString::Printf(TEXT("%03d"), V);
		for (int32 K = 0; K < T.Len(); ++K) Scr.Sprite(Gfx->Other(5, Base + (T[K] - '0')), X + K * 6, Y);
	};

	if (UI.Main == EPanel::Battle && UI.Battle.bScene && Gfx && Gfx->IsReady())
	{
		const FBattleUI& B = UI.Battle;
		Scr.Fill(0, 0, 320, 200, B.Back);
		Scr.PushClip(0, 0, 320, 200);
		const float DX = (float)B.SceneDX;
		const float DY = (float)B.SceneDY;
		auto Panel = [&](int32 I, int32 X, int32 Y)
		{
			if (I < 0 || I >= G->NU) return;
			FUiLayer L;
			G->UnitPanel(L, G->U[I], X, Y);
			PlayLayer(Scr, L, G, *Gfx, Scroll);
		};

		const FFD2Sprite Bg = Gfx->BattleBg(B.Bg, B.BgLut, B.Pal), Platform = Gfx->Platform(B.Platform, B.BgLut, B.Pal);
		const FBackdropTint* Tint = B.BgLut >= 0x0b && B.BgLut < 0x0b + UE_ARRAY_COUNT(BackdropTints) ? &BackdropTints[B.BgLut - 0x0b] : nullptr;
		Scr.Sprite(Bg, DX, 50 + DY);
		if (Tint && Bg.bReplaced) Scr.Fill(DX, 50 + DY, Bg.W, Bg.H, FLinearColor::FromSRGBColor(Tint->Wash));
		Scr.Sprite(Platform, DX + 164 + B.PlatformDX, 157 + DY, Tint && Platform.bReplaced ? Tint->Platform : FLinearColor::White);
		Panel(B.PanelLow, B.SceneDX, 154 + B.SceneDY);
		Panel(B.PanelHigh, B.SceneDX + 171, 4 + B.SceneDY);

		// 2) effects behind the figures, 3) figures, 4) effects in front of them
		auto Effects = [&](bool bUnder)
		{
			for (int32 K = 0; K < B.NumFx; ++K)
			{
				const FBattleFx& Fx = B.Fx[K];
				if (Fx.bUnder != bUnder) continue;
				const FFD2AnimSet* An = Gfx->Effect(Fx.Entry);
				if (!An || !An->Frames.IsValidIndex(Fx.Frame)) continue;
				const FFD2AnimFrame& Fr = An->Frames[Fx.Frame];
				Scr.Sprite(Gfx->Frame(true, Fx.Entry, Fx.Frame, B.Pal), DX + Fr.X + Fx.X, Fr.Y + Fx.Y);
			}
		};
		Effects(true);
		for (int32 K = 0; K < B.NumFigs; ++K)
		{
			const FBattleFig& F = B.Figs[K];
			const FFD2AnimSet* An = Gfx->Figure(F.Entry);
			if (!An || !An->Frames.IsValidIndex(F.Frame)) continue;
			const FFD2AnimFrame& Fr = An->Frames[F.Frame];
			const int32 Paint = F.Flash ? F.Flash : F.bSolid ? 0x21 : 0;
			Scr.Sprite(Paint ? Gfx->Flash(F.Entry, F.Frame, Paint) : Gfx->Frame(false, F.Entry, F.Frame, B.Pal), DX + Fr.X + F.DX, Fr.Y + F.DY);
		}
		Effects(false);

		if (B.Streak >= 0) Scr.Sprite(Gfx->BattleBg(B.Streak), (float)B.StreakDX, 50 + DY);
		Scr.PopClip();
	}

	// ---- cut-scenes (ANI.DAT), the opening prologue scroll and full-screen pictures
	if (UI.Main == EPanel::Cinema && Gfx && Gfx->IsReady())
	{
		const FCinemaUI& C = UI.Cinema;
		Scr.Fill(0, 0, 320, 200, FLinearColor::Black);
		Scr.PushClip(0, 0, 320, 200);
		for (int32 K = 0; K < 5 && C.ScrollRow >= 0 && C.Picture < 0 && C.Afm < 0; ++K)
		{
			Scr.Sprite(Gfx->Other(0x45 + K, -1, 0x65), 0, K * 147.f - C.ScrollRow);
			if (C.bLightning) Scr.Sprite(Gfx->Lightning(0x45 + K), 0, K * 147.f - C.ScrollRow);
		}
		if (C.Picture >= 0) Scr.Sprite(Gfx->Other(C.Picture, -1, C.PicPal), 0, 0);
		if (C.Afm >= 0) Scr.Sprite(Gfx->Cutscene(C.Afm, C.Frame, C.Pal), 0, 0);
		Scr.PopClip();
		if (C.bSkipHint)
		{
			// Remake (user 11/01 "intro 애니메이션 스킵 기능"): bottom-right, pulsing
			const FString Hint = Loc(EStr::SkipHint);
			const float A = 0.55f + 0.35f * FMath::Sin((float)Now * 3.f);
			P.Shadowed(Hint, VW - P.Measure(Hint, 15).X - 24, VH - 40, 15, FLinearColor(0.85f, 0.85f, 0.9f, A));
		}
	}

	if (UI.Main == EPanel::Title && Gfx && Gfx->IsReady())
	{
		Scr.Sprite(Gfx->Other(7, 0, 8), 0, 0);
		const int32 LangItem = UI.TitleMenu.Num() - 1;
		for (int32 K = 0; K < LangItem; ++K) Scr.Sprite(Gfx->Other(7, 1 + K * 2 + (UI.TitleSel == K ? 1 : 0), 8), 129, 164 + K * 9);
		if (LangItem >= 0)
		{
			const float LY = (Scr.Org.Y + (164 + LangItem * 9 + 1) * Px) / FMath::Max(S, 0.01f);
			const bool bSel = UI.TitleSel == LangItem;
			P.Centered(bSel ? FString::Printf(TEXT("▶  %s  ◀"), *UI.TitleMenu[LangItem]) : UI.TitleMenu[LangItem], VW * 0.5f, LY, 15, bSel ? Gold : Dim);
			P.Text(Loc(EStr::Footer), 12, VH - 22, 11, Dim);
		}
	}

	// ---- banners between the phases
	const FPhaseUI& Ph = UI.Phase;
	if (bBoard && Gfx && Gfx->IsReady())
	{
		Scr.PushClip(MapX0, MapY0, MapWinW, MapWinH);
		if (Ph.Mosaic > 1) Scr.Sprite(D->Mosaic(), MapX0, MapY0);
		if (Ph.Picture >= 0)
		{
			Scr.Sprite(Gfx->Other(5, Ph.Picture), 0x59 - Ph.Slide, 0x56);
			Scr.Sprite(Gfx->Other(5, 0x51), 0xa9 + Ph.Slide, 0x56);
		}
		if (Ph.Sign >= 0) Scr.Sprite(Gfx->Other(5, Ph.Sign), 0x78, Ph.SignY);
		if (Ph.Sign >= 0x5a) Digits(G->Turn, 3, 171, Ph.SignY + (Ph.SignY == 0x54 ? 7 : 6), 0x2a);
		Scr.PopClip();
	}

	// ---- boxes, menus and texts
	if (Gfx && Gfx->IsReady())
	{
		const FUIState::FZoom& Z = UI.Zoom;
		const FScreen Near{ OutDrawElements, AllottedGeometry, &White, P.Layer, Px * 128 / Z.Step, Scr.Org + FVector2D(160 - (float)Z.X / Z.Step, 100 - (float)Z.Y / Z.Step) * Px };
		if (Z.Step != 0x80) Scr.PushClip(0, 0, 320, 200);
		for (const FUiLayer& L : UI.Layers) PlayLayer(Near, L, G, *Gfx, Scroll);
		if (Z.Step != 0x80) Scr.PopClip();
	}
	if (UI.bSkipHint)
	{
		const FString Hint = Loc(EStr::TalkSkipHint);
		const FVector2D At = Scr.Design(313, G->TextTop > 100 ? 111 : 89, S);
		P.Shadowed(Hint, At.X - P.Measure(Hint, 12).X, G->TextTop > 100 ? At.Y - 22 : At.Y, 12, FLinearColor(0.85f, 0.85f, 0.9f, 0.8f));
	}

	// ---- screen fade / flash
	if (UI.Fade != 0.f)
	{
		TSharedPtr<ICustomSlateElement>& Next = Darken[DarkenNext++ % UE_ARRAY_COUNT(Darken)];
		Next = MakeShared<FDarken>(UI.Fade, AllottedGeometry.GetRenderBoundingRect());
		FSlateDrawElement::MakeCustom(OutDrawElements, ++P.Layer, Next);
	}
	if (UI.Flash.A > 0.f) P.Box(0, 0, VW, VH, UI.Flash);

	// ---- map zoom shown for a moment after a wheel / +- step
	if (bBoard && FPlatformTime::Seconds() - AFD2Director::MapScaleChangedAt() < 1.5)
	{
		const FString Sign = FString::Printf(TEXT("x%g"), GetMapScale());
		const FVector2D At = Scr.Design(296.5f, 15.5f, S);
		if (const FFD2Sprite Plate = Gfx ? Gfx->Ui(TEXT("box_4x2")) : FFD2Sprite(); Plate.IsValid()) Scr.Stretch(Plate, 279, 6, 35, 19);
		else Scr.Fill(279, 6, 35, 19, FLinearColor(0, 0, 0, 0.55f));
		P.Centered(Sign, At.X, At.Y - P.Measure(Sign, 22).Y * 0.5f, 22, Gold);
	}

	return P.Layer + 1;
}
