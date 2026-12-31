#include "FD2DevMenu.h"
#include "FD2Director.h"
#include "FD2Host.h"
#include "FD2Assets.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

using namespace FD2;

void SFD2DevMenu::Construct(const FArguments& InArgs)
{
	Director = InArgs._Director;
	SetVisibility(EVisibility::SelfHitTestInvisible);
	FFD2Host* H = Director->GetHost();
	FGame* G = H->Game();
	if (!G) return;
	Chapter = FMath::Clamp(G->Stage, 0, 29);
	auto OnOff = [](bool b) { return FString(b ? TEXT("켬") : TEXT("끔")); };
	auto Switch = [&](const TCHAR* Name, bool& b) { Rows.Add({ Name, [OnOff, &b] { return OnOff(b); }, [&b](int32) { b = !b; } }); };
	auto Order = [&](const TCHAR* Name, const TCHAR* What, const TCHAR* Say)
	{
		Rows.Add({ Name, nullptr, [this, H, What = FString(What), Say = FString(Say)](int32 Dir) { if (Dir) return; H->Order(What); bOpen = false; Tell(Say); } });
	};
	Rows.Add({ TEXT("장 선택"), [this, G] { return FString::Printf(TEXT("%d장 · %s"), Chapter + 1, *G->Data.PlainString(0, 0x226 + Chapter)); }, [this](int32 Dir) { Chapter = (Chapter + (Dir ? Dir : 1) + 30) % 30; } });
	Rows.Add({ TEXT("시작하는 곳"), [G] { return FString(G->bDevTown ? TEXT("앞 마을부터 (정비)") : TEXT("바로 전투 맵")); }, [G](int32) { G->bDevTown = !G->bDevTown; } });
	Rows.Add({ TEXT("파티"), [G] { return FString(G->bDevOwnParty ? TEXT("지금 파티 그대로") : TEXT("그 장에 맞는 파티")); }, [G](int32) { G->bDevOwnParty = !G->bDevOwnParty; } });
	Rows.Add({ TEXT("▶ 이 장으로 이동"), nullptr, [this, H](int32 Dir) { if (Dir) return; H->GoToStage(Chapter); bOpen = false; Tell(FString::Printf(TEXT("%d장으로 이동"), Chapter + 1)); } });
	Rows.Add({ TEXT("게임 속도 (Tab)"), [H] { return FString::Printf(TEXT("×%d"), (int32)H->GetSpeed()); }, [H](int32 Dir) { H->StepSpeed(Dir < 0 ? -1 : 1); } });
	Switch(TEXT("대사 자동 건너뛰기"), G->bNoTalk);
	Rows.Add({ TEXT("전투 장면"), [G] { return FString(G->QuickBattle ? TEXT("생략 (맵에서 바로)") : TEXT("보기")); }, [G](int32) { G->QuickBattle ^= 1; } });
	Switch(TEXT("아군 무적"), G->bDevGuard);
	Switch(TEXT("한 방에 처치"), G->bDevKill);
	Order(TEXT("아군 모두 회복"), TEXT("heal"), TEXT("아군 모두 회복"));
	Order(TEXT("아군 모두 다시 행동"), TEXT("ready"), TEXT("아군 모두 다시 행동"));
	Order(TEXT("아군 레벨 +5"), TEXT("level"), TEXT("아군 레벨 +5"));
	Rows.Add({ TEXT("금화 +10000"), [G] { return FString::FromInt(G->Gold); }, [this, G](int32 Dir) { if (Dir >= 0) { G->Gold += 10000; G->Touch(); } } });
	Order(TEXT("이번 전투 바로 승리"), TEXT("win"), TEXT("전투 승리"));
	Order(TEXT("전투 저장 (F5)"), TEXT("save"), TEXT("전투 저장"));
	Order(TEXT("전투 불러오기 (F9)"), TEXT("load"), TEXT("전투 불러오기"));

	const TSharedPtr<const FCompositeFont>& Letters = Director->GetAssets()->UiFont();
	auto Font = [&](int32 Size) { return Letters ? FSlateFontInfo(Letters, Size) : FCoreStyle::GetDefaultFontStyle("Regular", Size); };
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(10, 4, 10, 8)[ SNew(STextBlock).Font(Font(18)).ColorAndOpacity(FLinearColor(1.f, 0.8f, 0.35f)).Text(FText::FromString(TEXT("개발 메뉴"))) ];
	for (int32 I = 0; I < Rows.Num(); ++I)
	{
		auto Colour = [this, I] { return FSlateColor(I == Sel ? FLinearColor(1.f, 0.9f, 0.55f) : FLinearColor(0.85f, 0.88f, 0.95f)); };
		Box->AddSlot().AutoHeight()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).Padding(FMargin(10, 3))
			.BorderBackgroundColor_Lambda([this, I] { return FSlateColor(I == Sel ? FLinearColor(0.1f, 0.2f, 0.5f, 0.9f) : FLinearColor::Transparent); })
			.OnMouseButtonDown_Lambda([this, I](const FGeometry&, const FPointerEvent& E) { Run(I, E.GetEffectingButton() == EKeys::RightMouseButton ? -1 : Rows[I].Value ? 1 : 0); return FReply::Handled(); })
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1)[ SNew(STextBlock).Font(Font(14)).ColorAndOpacity_Lambda(Colour).Text(FText::FromString(Rows[I].Name)) ]
				+ SHorizontalBox::Slot().AutoWidth()[ SNew(STextBlock).Font(Font(14)).ColorAndOpacity_Lambda(Colour).Text_Lambda([this, I] { return Rows[I].Value ? FText::FromString(TEXT("◀ ") + Rows[I].Value() + TEXT(" ▶")) : FText(); }) ]
			]
		];
	}
	Box->AddSlot().AutoHeight().Padding(10, 8, 10, 4)[ SNew(STextBlock).Font(Font(11)).ColorAndOpacity(FLinearColor(0.6f, 0.65f, 0.75f)).Text(FText::FromString(TEXT("↑ ↓ 고르기 · ← → 바꾸기 · Enter 실행 · F10 / Esc 닫기 (마우스도 됩니다)"))) ];
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.012f, 0.02f, 0.05f, 0.94f)).Padding(12)
			.Visibility_Lambda([this] { return bOpen ? EVisibility::Visible : EVisibility::Collapsed; })
			[ SNew(SBox).WidthOverride(560)[ Box ] ]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 4)
		[
			SNew(STextBlock).Visibility(EVisibility::HitTestInvisible).Font(Font(13)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f)).ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor::Black)
			.Text_Raw(this, &SFD2DevMenu::StatusText)
		]
	];
}

FText SFD2DevMenu::StatusText() const
{
	const AFD2Director* D = Director.Get();
	const FGame* G = D && D->GetHost() ? D->GetHost()->Game() : nullptr;
	if (!G || D->GetHost()->IsReplay()) return FText();
	TArray<FString> On;
	if (D->GetHost()->GetSpeed() > 1) On.Add(FString::Printf(TEXT("▶▶ ×%d"), (int32)D->GetHost()->GetSpeed()));
	if (G->bNoTalk) On.Add(TEXT("대사 건너뜀"));
	if (G->bDevGuard) On.Add(TEXT("아군 무적"));
	if (G->bDevKill) On.Add(TEXT("한 방에 처치"));
	if (FPlatformTime::Seconds() - SaidAt < 2.5) On.Add(Said);
	else if (G->UI.Main == EPanel::Title && !bOpen) On.Add(TEXT("F10 개발 메뉴 · Tab 빨리감기"));
	return FText::FromString(FString::Join(On, TEXT("  ·  ")));
}

void SFD2DevMenu::Tell(const FString& What)
{
	Said = What;
	SaidAt = FPlatformTime::Seconds();
}

void SFD2DevMenu::Run(int32 Row, int32 Dir)
{
	Sel = Row;
	if (Rows.IsValidIndex(Row)) Rows[Row].Do(Dir);
}

bool SFD2DevMenu::OnKey(const FKey& Key)
{
	AFD2Director* D = Director.Get();
	if (!D || Rows.Num() == 0) return false;
	FFD2Host* H = D->GetHost();
	if (Key == EKeys::F10)
	{
		bOpen = !bOpen;
		if (bOpen && H->Game()->bHaveState) Chapter = FMath::Clamp(H->Game()->Stage, 0, 29);
		return true;
	}
	if (Key == EKeys::Tab) { H->StepSpeed(1); return true; }
	if (Key == EKeys::F5) { H->Order(TEXT("save")); Tell(TEXT("전투 저장")); return true; }
	if (Key == EKeys::F9) { H->Order(TEXT("load")); Tell(TEXT("전투 불러오기")); return true; }
	if (!bOpen) return false;
	if (Key == EKeys::Up || Key == EKeys::W) Sel = (Sel + Rows.Num() - 1) % Rows.Num();
	else if (Key == EKeys::Down || Key == EKeys::S) Sel = (Sel + 1) % Rows.Num();
	else if (Key == EKeys::Left || Key == EKeys::A) Run(Sel, -1);
	else if (Key == EKeys::Right || Key == EKeys::D) Run(Sel, 1);
	else if (Key == EKeys::Enter || Key == EKeys::SpaceBar) Run(Sel, 0);
	else if (Key == EKeys::Escape || Key == EKeys::BackSpace) bOpen = false;
	return true;
}
