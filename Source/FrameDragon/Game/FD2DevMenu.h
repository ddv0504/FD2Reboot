// Development menu over the game (F10): chapter to go to, speed, invincible party and so on, and the line at the top that names what is switched on.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AFD2Director;
class SVerticalBox;

class SFD2DevMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFD2DevMenu) {}
		SLATE_ARGUMENT(AFD2Director*, Director)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	// Keys come from SFD2Overlay, which has the focus: true if this one was for the menu.
	bool OnKey(const FKey& Key);
	bool IsOpen() const { return bOpen; }

private:
	struct FRow
	{
		FString Name;
		TFunction<FString()> Value;      // what stands at the right; none: only Enter does something
		TFunction<void(int32)> Do;       // -1 left, 1 right, 0 Enter
	};
	void Run(int32 Row, int32 Dir);
	void Tell(const FString& What);
	FText StatusText() const;

	TArray<FRow> Rows;
	int32 Sel = 0;
	int32 Chapter = 0;
	bool bOpen = false;
	FString Said;
	double SaidAt = -100;
	TWeakObjectPtr<AFD2Director> Director;
};
