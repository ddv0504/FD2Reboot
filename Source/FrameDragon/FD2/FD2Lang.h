// Language support: UI strings for the port's own menus, plus per-language
// overrides for the original game text (see FData::Chunks).
#pragma once

#include "CoreMinimal.h"

namespace FD2
{
	enum class ELang : uint8 { ZhHant = 0, ZhHans, Ko, En, Ja, Count };

	enum class EStr : uint16
	{
		Language, NewGame, ContinueChapter, LoadBattle,
		Footer, SkipHint, TalkSkipHint, WinIf, LoseIf, RosterMax, RosterLeft,
		Count
	};

	const TCHAR* LangName(ELang L);
	const TCHAR* LangCode(ELang L);
	const TCHAR* Tr(EStr S, ELang L);
	// "은(는)", "이(가)", "을(를)", "(으)로" after a name or a number: the one that fits it
	FString Particles(FString S);
}
