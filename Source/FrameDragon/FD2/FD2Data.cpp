#include "FD2Data.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/FileManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFD2Data, Log, All);

namespace FD2
{
	static uint32 RdU32(const TArray<uint8>& B, int64 O)
	{
		if (O < 0 || O + 4 > B.Num()) return 0;
		return (uint32)B[O] | ((uint32)B[O + 1] << 8) | ((uint32)B[O + 2] << 16) | ((uint32)B[O + 3] << 24);
	}
	static uint16 RdU16(const TArray<uint8>& B, int64 O)
	{
		if (O < 0 || O + 2 > B.Num()) return 0;
		return (uint16)(B[O] | (B[O + 1] << 8));
	}

	// ------------------------------------------------------------------ archive
	bool FArchive::Load(const FString& Path)
	{
		Bytes.Reset();
		Offsets.Reset();
		if (!FFileHelper::LoadFileToArray(Bytes, *Path)) return false;
		if (Bytes.Num() < 10 || FMemory::Memcmp(Bytes.GetData(), "LLLLLL", 6) != 0) { Bytes.Reset(); return false; }
		const uint32 First = RdU32(Bytes, 6);
		const int32 N = (int32)((First - 6) / 4);
		for (int32 I = 0; I < N; ++I) Offsets.Add(RdU32(Bytes, 6 + I * 4));
		return true;
	}

	int32 FArchive::EntrySize(int32 Index) const
	{
		if (!Offsets.IsValidIndex(Index)) return 0;
		const uint32 End = Index + 1 < Offsets.Num() ? Offsets[Index + 1] : (uint32)Bytes.Num();
		return End > Offsets[Index] ? (int32)(End - Offsets[Index]) : 0;
	}

	TArray<uint8> FArchive::Entry(int32 Index) const
	{
		TArray<uint8> Out;
		const int32 Size = EntrySize(Index);
		if (Size > 0 && (int64)Offsets[Index] + Size <= Bytes.Num())
		{
			Out.Append(Bytes.GetData() + Offsets[Index], Size);
		}
		return Out;
	}

	// ------------------------------------------------------------------ LE image
	bool FExeImage::Load(const FString& ExePath, FString& OutError)
	{
		TArray<uint8> D;
		if (!FFileHelper::LoadFileToArray(D, *ExePath)) { OutError = TEXT("FD2.EXE not found"); return false; }

		// Find the MZ stub whose e_lfanew points at "LE\0\0" (DOS/4GW bound executable).
		int64 Stub = -1, Le = -1;
		for (int64 I = 0; I + 0x40 < D.Num(); ++I)
		{
			if (D[I] != 'M' || D[I + 1] != 'Z') continue;
			const uint32 Lf = RdU32(D, I + 0x3c);
			if (Lf > 0 && I + (int64)Lf + 4 < (int64)D.Num() && D[I + Lf] == 'L' && D[I + Lf + 1] == 'E' && D[I + Lf + 2] == 0 && D[I + Lf + 3] == 0)
			{
				Stub = I;
				Le = I + Lf;
				break;
			}
		}
		if (Le < 0) { OutError = TEXT("LE header not found in FD2.EXE"); return false; }

		const uint32 NPages = RdU32(D, Le + 0x14);
		const uint32 PageSize = RdU32(D, Le + 0x28);
		const uint32 LastPage = RdU32(D, Le + 0x2c);
		const uint32 ObjTab = RdU32(D, Le + 0x40);
		const uint32 NObj = RdU32(D, Le + 0x44);
		const uint32 PageTab = RdU32(D, Le + 0x48);
		const uint32 FixPageTab = RdU32(D, Le + 0x68);
		const uint32 FixRecTab = RdU32(D, Le + 0x6c);
		const int64 DataPages = Stub + RdU32(D, Le + 0x80);

		struct FObj { uint32 VSize, Base, Flags, PageIndex, PageCount, VA; };
		TArray<FObj> Objs;
		uint32 Rva = 0x1000;
		for (uint32 N = 0; N < NObj; ++N)
		{
			const int64 O = Le + ObjTab + N * 24;
			FObj Ob{ RdU32(D, O), RdU32(D, O + 4), RdU32(D, O + 8), RdU32(D, O + 12), RdU32(D, O + 16), 0 };
			Ob.VA = Base + Rva;
			Rva += (Ob.VSize + 0xfff) & ~0xfffu;
			Objs.Add(Ob);
		}
		Mem.SetNumZeroed(Rva);

		TArray<TPair<int32, int32>> PageToObj; // page index -> (object, page-in-object)
		PageToObj.SetNum(NPages);
		for (int32 N = 0; N < Objs.Num(); ++N)
		{
			for (uint32 K = 0; K < Objs[N].PageCount; ++K)
			{
				const uint32 P = Objs[N].PageIndex - 1 + K;
				if (P < NPages) PageToObj[P] = TPair<int32, int32>(N, (int32)K);
				const int64 PE = Le + PageTab + P * 4;
				const uint32 PNum = ((uint32)D[PE] << 16) | ((uint32)D[PE + 1] << 8) | D[PE + 2];
				const int64 Src = DataPages + (int64)(PNum - 1) * PageSize;
				const uint32 Size = PNum == NPages ? LastPage : PageSize;
				const uint32 Dst = Objs[N].VA - Base + K * PageSize;
				const uint32 Lim = FMath::Min<uint32>(Size, Objs[N].VSize > K * PageSize ? Objs[N].VSize - K * PageSize : 0);
				if (Src >= 0 && Src + Lim <= D.Num() && Dst + Lim <= (uint32)Mem.Num())
				{
					FMemory::Memcpy(&Mem[Dst], &D[Src], Lim);
				}
			}
		}

		// Apply internal fixups against the flat layout.
		for (uint32 P = 0; P < NPages; ++P)
		{
			int64 O = Le + FixRecTab + RdU32(D, Le + FixPageTab + P * 4);
			const int64 E = Le + FixRecTab + RdU32(D, Le + FixPageTab + (P + 1) * 4);
			const int32 Obj = PageToObj[P].Key;
			const int32 K = PageToObj[P].Value;
			while (O < E)
			{
				const uint8 Src = D[O], Flg = D[O + 1];
				O += 2;
				const uint8 SType = Src & 0x0f;
				const bool bList = (Src & 0x20) != 0;
				int32 Count = 1;
				int16 SrcOff = 0;
				if (bList) { Count = D[O]; O += 1; }
				else { SrcOff = (int16)RdU16(D, O); O += 2; }
				if ((Flg & 3) != 0) { OutError = TEXT("unsupported external fixup"); return false; }
				uint32 TObj;
				if (Flg & 0x40) { TObj = RdU16(D, O); O += 2; } else { TObj = D[O]; O += 1; }
				uint32 TOff = 0;
				if (SType != 0x02)
				{
					if (Flg & 0x10) { TOff = RdU32(D, O); O += 4; } else { TOff = RdU16(D, O); O += 2; }
				}
				auto Apply = [&](int16 So)
				{
					if (TObj < 1 || TObj > (uint32)Objs.Num()) return;
					const int64 Pos = (int64)K * PageSize + So;
					const FObj& Ob = Objs[Obj];
					if (Pos < 0 || Pos >= Ob.VSize) return;
					const uint32 Target = Objs[TObj - 1].VA + TOff;
					const int64 At = (int64)(Ob.VA - Base) + Pos;
					const int64 Avail = (int64)Ob.VSize - Pos;
					uint8 Buf[4];
					if (SType == 0x07 || SType == 0x06)
					{
						FMemory::Memcpy(Buf, &Target, 4);
					}
					else if (SType == 0x08)
					{
						const int32 Rel = (int32)Target - (int32)(Ob.VA + Pos + 4);
						FMemory::Memcpy(Buf, &Rel, 4);
					}
					else if (SType == 0x05)
					{
						const uint16 T16 = (uint16)Target;
						FMemory::Memcpy(Buf, &T16, 2);
						for (int32 I = 0; I < 2 && I < Avail; ++I) Mem[At + I] = Buf[I];
						return;
					}
					else return;
					for (int32 I = 0; I < 4 && I < Avail; ++I) Mem[At + I] = Buf[I];
				};
				if (bList)
				{
					for (int32 I = 0; I < Count; ++I) { Apply((int16)RdU16(D, O)); O += 2; }
				}
				else
				{
					Apply(SrcOff);
				}
			}
		}
		UE_LOG(LogFD2Data, Log, TEXT("FD2.EXE LE image: %d objects, %u bytes"), Objs.Num(), Rva);
		return true;
	}

	// ------------------------------------------------------------------ data
	FString FindGameDir()
	{
		FString Dir;
		if (FParse::Value(FCommandLine::Get(), TEXT("FD2Data="), Dir) && FPaths::FileExists(Dir / TEXT("FD2.EXE"))) return Dir;
		if (GConfig && GConfig->GetString(TEXT("FD2"), TEXT("DataDir"), Dir, GGameIni) && FPaths::FileExists(Dir / TEXT("FD2.EXE"))) return Dir;
		const TCHAR* Defaults[] = {
			TEXT("E:/REA_Test/\u708E\u9F99\u9A91\u58EB\u56E2" "2" "\u9EC4\u91D1\u57CE\u4E4B\u8C1C"),
			TEXT("C:/FD2"),
		};
		for (const TCHAR* D : Defaults)
		{
			if (FPaths::FileExists(FString(D) / TEXT("FD2.EXE"))) return D;
		}
		const FString Local = FPaths::ProjectDir() / TEXT("FD2Game");
		if (FPaths::FileExists(Local / TEXT("FD2.EXE"))) return Local;
		return FString();
	}

	bool FData::Load(const FString& InDir, FString& OutError)
	{
		GameDir = InDir;
		bLoaded = false;
		if (GameDir.IsEmpty()) { OutError = TEXT("Original FD2 directory not configured (set [FD2] DataDir in Config/DefaultGame.ini or -FD2Data=)"); return false; }
		if (!Exe.Load(GameDir / TEXT("FD2.EXE"), OutError)) return false;
		if (!Field.Load(GameDir / TEXT("FDFIELD.DAT"))) { OutError = TEXT("FDFIELD.DAT missing"); return false; }
		if (!Shape.Load(GameDir / TEXT("FDSHAP.DAT"))) { OutError = TEXT("FDSHAP.DAT missing"); return false; }
		if (!Text.Load(GameDir / TEXT("FDTXT.DAT"))) { OutError = TEXT("FDTXT.DAT missing"); return false; }
		Music.Load(GameDir / TEXT("FDMUS.DAT"));
		Figani.Load(GameDir / TEXT("FIGANI.DAT"));
		Ani.Load(GameDir / TEXT("ANI.DAT"));
		Other.Load(GameDir / TEXT("FDOTHER.DAT"));
		Dato.Load(GameDir / TEXT("DATO.DAT"));
		Font = Other.Entry(4);
		FFileHelper::LoadFileToArray(Font16, *(FPaths::ProjectDir() / TEXT("FD2Data/fonts/font16.bin")));
		TextBanks.Reset();
		for (int32 I = 0; I < Text.Num(); ++I) TextBanks.Add(Text.Entry(I));
		LoadGlyphMap();
		bLoaded = true;
		return true;
	}

	bool FData::LoadGlyphMap()
	{
		Glyphs.Reset();
		FString Body;
		const FString Path = FPaths::ProjectDir() / TEXT("FD2Data/glyphmap.txt");
		if (!FFileHelper::LoadFileToString(Body, *Path))
		{
			UE_LOG(LogFD2Data, Warning, TEXT("glyph map not found: %s"), *Path);
			return false;
		}
		TArray<FString> Lines;
		Body.ParseIntoArrayLines(Lines, false);
		for (const FString& L : Lines)
		{
			FString A, B;
			if (!L.Split(TEXT("\t"), &A, &B)) continue;
			const int32 Idx = FCString::Atoi(*A);
			if (Idx < 0 || Idx > 4096) continue;
			if (Glyphs.Num() <= Idx) Glyphs.SetNum(Idx + 1);
			if (B.Len() != 1 || GlyphOf.Contains(B[0]))
			{
				Meant.Add((TCHAR)(0xE000 + Idx), B);
				B = FString::Chr((TCHAR)(0xE000 + Idx));
			}
			else GlyphOf.Add(B[0], Idx);
			Glyphs[Idx] = B;
		}
		return true;
	}

	FString FData::GlyphChar(int32 Glyph) const
	{
		if (Glyphs.IsValidIndex(Glyph) && !Glyphs[Glyph].IsEmpty()) return Glyphs[Glyph];
		return FString::Printf(TEXT("<%d>"), Glyph);
	}

	const uint8* FData::Glyph(TCHAR C, int32& Width) const
	{
		const int32* Own = Lang == ELang::ZhHant || Lang == ELang::ZhHans ? GlyphOf.Find(C) : nullptr;
		const int32 I = C >= 0xE000 && C < 0xE000 + Glyphs.Num() ? C - 0xE000 : Own ? *Own : -1;
		Width = 16;
		if (I >= 0) return Font.IsValidIndex(I * 32 + 31) ? &Font[I * 32] : nullptr;
		const int32 At = C * 33;
		if (!Font16.IsValidIndex(At + 32)) return nullptr;
		Width = Font16[At];
		return Width ? &Font16[At + 1] : nullptr;
	}

	int32 FData::TextWidth(const FString& S) const
	{
		int32 Sum = 0, W = 0;
		for (const TCHAR C : S) if (Glyph(C, W)) Sum += W;
		return Sum;
	}

	bool FData::GetString(int32 Bank, int32 Index, TArray<int16>& Out) const
	{
		Out.Reset();
		if (!TextBanks.IsValidIndex(Bank)) return false;
		const TArray<uint8>& B = TextBanks[Bank];
		if (B.Num() < 2) return false;
		const int32 Count = RdU16(B, 0) / 2;
		if (Index < 0 || Index >= Count) return false;
		int64 P = RdU16(B, Index * 2);
		while (P + 2 <= B.Num())
		{
			const int16 V = (int16)RdU16(B, P);
			P += 2;
			Out.Add(V);
			if (V == TC_End) break;
			if (V == TC_PortraitTopById || V == TC_PortraitBottomById || V == TC_PortraitTopByUnit || V == TC_PortraitBottomByUnit)
			{
				Out.Add((int16)RdU16(B, P));
				P += 2;
			}
		}
		return Out.Num() > 0;
	}

	void FData::GetChunks(int32 Bank, int32 Index, TArray<FTextChunk>& Out) const
	{
		Out.Reset();
		TArray<int16> S;
		if (!GetString(Bank, Index, S)) return;
		FTextChunk Cur;
		for (int32 I = 0; I < S.Num(); ++I)
		{
			const int16 V = S[I];
			if (V >= 0) { Cur.Text += GlyphChar(V); ++Cur.Letters; continue; }
			if (V == TC_NewLine) { Cur.Text += TEXT("\n"); continue; }
			if (V == TC_Arg1) { Cur.Text += TEXT("{A1}"); continue; }
			if (V == TC_Arg2) { Cur.Text += TEXT("{A2}"); continue; }
			if (V == TC_Number) { Cur.Text += TEXT("{N}"); continue; }
			Cur.End = V;
			if (V == TC_PortraitTopById || V == TC_PortraitBottomById || V == TC_PortraitTopByUnit || V == TC_PortraitBottomByUnit)
			{
				Cur.Arg = I + 1 < S.Num() ? (uint16)S[++I] : 0;
			}
			Out.Add(Cur);
			Cur = FTextChunk();
			if (V == TC_End) break;
		}
		if (Out.Num() == 0 || Out.Last().End != TC_End) { Cur.End = TC_End; Out.Add(Cur); }
		// language
		for (int32 K = 0; K < Out.Num(); ++K)
		{
			if (Lang == ELang::ZhHant) continue;
			if (Lang == ELang::ZhHans) { Out[K].Text = Convert(Out[K].Text); continue; }
			const uint64 Key = ((uint64)Bank << 40) | ((uint64)Index << 16) | (uint64)K;
			if (const FString* O = Overrides.Find(Key)) Out[K].Text = *O;
		}
	}

	int32 FData::Letters(int32 Bank, int32 Index) const
	{
		TArray<FTextChunk> C;
		GetChunks(Bank, Index, C);
		int32 N = 0;
		for (const FTextChunk& K : C) N += K.Letters;
		return N;
	}

	FString FData::PlainString(int32 Bank, int32 Index) const
	{
		TArray<FTextChunk> C;
		GetChunks(Bank, Index, C);
		FString R;
		for (int32 K = 0; K < C.Num(); ++K)
		{
			R += C[K].Text;
			if (C[K].End != TC_End && !C[K].Text.IsEmpty()) R += TEXT("\n");
		}
		return R;
	}

	FString FData::Convert(const FString& S) const
	{
		FString R = S;
		for (TCHAR& Ch : R.GetCharArray())
		{
			if (const TCHAR* To = T2S.Find(Ch)) Ch = *To;
		}
		return R;
	}

	bool FData::HasTranslation(ELang L) const
	{
		if (L == ELang::ZhHant) return true;
		const FString Path = FPaths::ProjectDir() / (L == ELang::ZhHans ? FString(TEXT("FD2Data/t2s.txt")) : FString::Printf(TEXT("FD2Data/lang/%s.tsv"), LangCode(L)));
		return FPaths::FileExists(Path);
	}

	void FData::SetLanguage(ELang L)
	{
		Lang = L;
		LoadLanguageFiles();
	}

	void FData::LoadLanguageFiles()
	{
		Overrides.Reset();
		T2S.Reset();
		if (Lang == ELang::ZhHans)
		{
			FString Body;
			if (FFileHelper::LoadFileToString(Body, *(FPaths::ProjectDir() / TEXT("FD2Data/t2s.txt"))))
			{
				TArray<FString> Lines;
				Body.ParseIntoArrayLines(Lines);
				for (const FString& L : Lines) if (L.Len() >= 3 && L[1] == TEXT('\t')) T2S.Add(L[0], L[2]);
			}
			return;
		}
		if (Lang == ELang::ZhHant) return;
		FString Body;
		if (!FFileHelper::LoadFileToString(Body, *(FPaths::ProjectDir() / FString::Printf(TEXT("FD2Data/lang/%s.tsv"), LangCode(Lang))))) return;
		TArray<FString> Lines;
		Body.ParseIntoArrayLines(Lines);
		for (const FString& L : Lines)
		{
			if (L.StartsWith(TEXT("#"))) continue;
			TArray<FString> F;
			L.ParseIntoArray(F, TEXT("\t"), false);
			if (F.Num() < 4) continue;
			const uint64 Key = ((uint64)FCString::Atoi(*F[0]) << 40) | ((uint64)FCString::Atoi(*F[1]) << 16) | (uint64)FCString::Atoi(*F[2]);
			Overrides.Add(Key, F[3].Replace(TEXT("\\n"), TEXT("\n")));
		}
	}
}
