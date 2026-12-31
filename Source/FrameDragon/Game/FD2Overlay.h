// 2D presentation and keyboard input for the FD2 port, drawn immediately from FGame::UI.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Brushes/SlateColorBrush.h"

class AFD2Director;

class FRAMEDRAGON_API SFD2Overlay : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFD2Overlay) : _MapPx(0.f) {}
		SLATE_ARGUMENT(AFD2Director*, Director)
		SLATE_ARGUMENT(float, MapPx)   // > 0: only the map window, with this many units per original pixel
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }
	// gamepad RB / RT held (fast-forward, like Shift)
	bool IsPadFastForward() const { return bPadFast; }

private:
	bool bPadFast = false;
	float MapPx = 0.f;
	mutable TSharedPtr<ICustomSlateElement> Darken[4];   // Slate only borrows them, the render thread is a few frames behind
	mutable uint32 DarkenNext = 0;
	TWeakObjectPtr<AFD2Director> Director;
	FSlateColorBrush White = FSlateColorBrush(FLinearColor::White);
};
