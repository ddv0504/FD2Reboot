#include "FD2Lang.h"

namespace FD2
{
	// columns: 繁體 (original), 简体, 한국어, English, 日本語
	static const TCHAR* GTable[(int32)EStr::Count][(int32)ELang::Count] = {
		{ TEXT("語言"), TEXT("语言"), TEXT("언어"), TEXT("Language"), TEXT("言語") },
		{ TEXT("新遊戲"), TEXT("新游戏"), TEXT("새 게임"), TEXT("New Game"), TEXT("ニューゲーム") },
		{ TEXT("繼續（章節存檔）"), TEXT("继续（章节存档）"), TEXT("이어하기 (장 세이브)"), TEXT("Continue (Chapter Save)"), TEXT("つづき（章セーブ）") },
		{ TEXT("讀取戰鬥存檔"), TEXT("读取战斗存档"), TEXT("전투 중 저장 불러오기"), TEXT("Load Battle Save"), TEXT("戦闘中セーブをロード") },
		{ TEXT("FrameDragon · Unreal Engine 5.8 · 邏輯移植自 FD2.EXE（未附帶原版素材）"), TEXT("FrameDragon · Unreal Engine 5.8 · 逻辑移植自 FD2.EXE（未附带原版素材）"), TEXT("FrameDragon · Unreal Engine 5.8 · FD2.EXE 로직 이식 (원본 에셋 미포함)"), TEXT("FrameDragon · Unreal Engine 5.8 · logic ported from FD2.EXE (no original assets bundled)"), TEXT("FrameDragon · Unreal Engine 5.8 · FD2.EXE のロジックを移植（オリジナル素材は同梱していません）") },
		{ TEXT("按任意鍵略過 ▶▶"), TEXT("按任意键跳过 ▶▶"), TEXT("아무 키 · 클릭: 건너뛰기 ▶▶"), TEXT("Press any key to skip ▶▶"), TEXT("いずれかのキーでスキップ ▶▶") },
		{ TEXT("Esc · 右鍵: 略過對話 ▶▶"), TEXT("Esc · 右键: 跳过对话 ▶▶"), TEXT("Esc · 우클릭: 대사 스킵 ▶▶"), TEXT("Esc · right click: skip talk ▶▶"), TEXT("Esc · 右クリック: 会話スキップ ▶▶") },
		{ TEXT("·勝利條件·"), TEXT("·胜利条件·"), TEXT("·승리 조건·"), TEXT("·VICTORY·"), TEXT("·勝利条件·") },
		{ TEXT("·失敗條件·"), TEXT("·失败条件·"), TEXT("·패배 조건·"), TEXT("·DEFEAT·"), TEXT("·敗北条件·") },
		{ TEXT("出戰人數"), TEXT("出战人数"), TEXT("출전 인원"), TEXT("PARTY"), TEXT("出撃人数") },
		{ TEXT("剩餘人數"), TEXT("剩余人数"), TEXT("남은 인원"), TEXT("LEFT"), TEXT("残り人数") },
	};

	const TCHAR* LangName(ELang L)
	{
		static const TCHAR* Names[] = { TEXT("繁體中文 (原文)"), TEXT("简体中文"), TEXT("한국어"), TEXT("English"), TEXT("日本語") };
		return Names[FMath::Clamp((int32)L, 0, (int32)ELang::Count - 1)];
	}

	const TCHAR* LangCode(ELang L)
	{
		static const TCHAR* Codes[] = { TEXT("zh-Hant"), TEXT("zh-Hans"), TEXT("ko"), TEXT("en"), TEXT("ja") };
		return Codes[FMath::Clamp((int32)L, 0, (int32)ELang::Count - 1)];
	}

	const TCHAR* Tr(EStr S, ELang L)
	{
		const int32 I = FMath::Clamp((int32)S, 0, (int32)EStr::Count - 1);
		return GTable[I][FMath::Clamp((int32)L, 0, (int32)ELang::Count - 1)];
	}

	FString Particles(FString S)
	{
		static const TCHAR* Both[] = { TEXT("은(는)"), TEXT("이(가)"), TEXT("을(를)"), TEXT("(으)로") };
		static const uint8 Digit[10] = { 1, 8, 0, 1, 0, 0, 1, 8, 8, 0 };     // as they are read: 영 일 이 삼 사 오 육 칠 팔 구
		for (const TCHAR* P : Both)
		{
			for (int32 At; (At = S.Find(P, ESearchCase::CaseSensitive)) > 0; )
			{
				const TCHAR C = S[At - 1];
				const int32 End = C >= 0xac00 && C <= 0xd7a3 ? (C - 0xac00) % 28 : FChar::IsDigit(C) ? Digit[C - '0'] : 0;     // final consonant, 8 = ㄹ
				S = S.Left(At) + (P[0] != '(' ? FString::Chr(End ? P[0] : P[2]) : FString(End && End != 8 ? TEXT("으로") : TEXT("로"))) + S.RightChop(At + 4);
			}
		}
		return S;
	}
}
