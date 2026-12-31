// Runtime access to the user's original FD2 installation.
// Nothing from the original game is shipped with the project: the executable's
// static tables and the DAT archives are read from the configured directory.
#pragma once

#include "CoreMinimal.h"
#include "FD2Types.h"
#include "FD2Lang.h"

namespace FD2
{
	// "LLLLLL" archive: magic(6) + uint32 absolute offsets.
	class FArchive
	{
	public:
		bool Load(const FString& Path);
		int32 Num() const { return Offsets.Num(); }
		// Copy of entry i (empty if out of range).
		TArray<uint8> Entry(int32 Index) const;
		int32 EntrySize(int32 Index) const;
		bool IsLoaded() const { return Bytes.Num() > 0; }
	private:
		TArray<uint8> Bytes;
		TArray<uint32> Offsets;
	};

	class FExeImage
	{
	public:
		static constexpr uint32 Base = 0x400000;
		bool Load(const FString& ExePath, FString& OutError);
		bool IsLoaded() const { return Mem.Num() > 0; }

		uint8 U8(uint32 VA) const { return Ok(VA, 1) ? Mem[VA - Base] : 0; }
		int8 S8(uint32 VA) const { return (int8)U8(VA); }
		uint16 U16(uint32 VA) const { return Ok(VA, 2) ? (uint16)(Mem[VA - Base] | (Mem[VA - Base + 1] << 8)) : 0; }
		int16 S16(uint32 VA) const { return (int16)U16(VA); }
		uint32 U32(uint32 VA) const
		{
			return Ok(VA, 4) ? (uint32)Mem[VA - Base] | ((uint32)Mem[VA - Base + 1] << 8) |
				((uint32)Mem[VA - Base + 2] << 16) | ((uint32)Mem[VA - Base + 3] << 24) : 0;
		}
		int32 S32(uint32 VA) const { return (int32)U32(VA); }
		const uint8* Ptr(uint32 VA) const { return Ok(VA, 1) ? &Mem[VA - Base] : nullptr; }
		double F64(uint32 VA) const { double D = 0; if (Ok(VA, 8)) FMemory::Memcpy(&D, &Mem[VA - Base], 8); return D; }

	private:
		bool Ok(uint32 VA, uint32 N) const { return VA >= Base && VA - Base + N <= (uint32)Mem.Num(); }
		TArray<uint8> Mem;
	};

	// A run of text between control codes. Text may contain the tokens {A1}, {A2}
	// (system strings TextArg1/TextArg2) and {N} (TextNum).
	struct FTextChunk
	{
		FString Text;
		int16 End = TC_End;  // TC_End, TC_Page or a portrait code
		int32 Arg = 0;       // portrait code argument
		int32 Letters = 0;   // glyphs of the original text, without its {A1} {A2} {N}
	};

	class FData
	{
	public:
		bool Load(const FString& GameDir, FString& OutError);
		bool IsLoaded() const { return bLoaded; }
		const FString& Dir() const { return GameDir; }

		FExeImage Exe;
		FArchive Field;   // FDFIELD.DAT
		FArchive Shape;   // FDSHAP.DAT (only tile attribute entries are used)
		FArchive Text;    // FDTXT.DAT
		FArchive Music;   // FDMUS.DAT (not played; ids only)
		FArchive Figani;  // FIGANI.DAT (battle animation frame tables)
		FArchive Ani;     // ANI.DAT (AFM cut-scenes; frame counts)
		FArchive Other;   // FDOTHER.DAT (effect animation frame tables)
		FArchive Dato;    // DATO.DAT (portraits; only for FUiCanvas)

		// --- static tables (addresses from the analysis) ---
		const uint8* Item(int32 I) const { return Exe.Ptr(0x4462ad + I * 0x17); }      // 23 bytes
		int32 Price(int32 I) const { const uint8* D = Item(I); return D[0x13] | D[0x14] << 8; }
		const uint8* TerrainCost(int32 Class) const { return Exe.Ptr(0x447646 + Class * 0x14); }
		const uint8* ClassEquip(int32 Class) const { return Exe.Ptr(0x44788a + Class * 7); }
		const uint8* WeaponAnim(int32 Kind) const { return Exe.Ptr(Exe.U32(0x447955 + Kind * 4)); }
		const uint8* Spell(int32 S) const { return Exe.Ptr(0x4479fd + S * 7); }           // 7 bytes
		const uint8* Monster(int32 M) const { return Exe.Ptr(0x447af9 + M * 10); }         // 10 bytes
		const uint8* CharBase(int32 T) const { return Exe.Ptr(0x447da1 + T * 0x18); }      // 24 bytes
		const uint8* Growth(int32 T) const { return Exe.Ptr(0x4480a1 + T * 0xb); }         // 11 bytes
		const uint8* Town(int32 Stage) const { return Exe.Ptr(0x44838d + (Stage - 1) * 0x1f); }
		const uint8* SpellLearn(int32 G) const { return Exe.Ptr(0x4486b3 + G * 0xc); }     // 6 x {level, spell}
		const uint8* Promotion(int32 T) const { return Exe.Ptr(0x4475fe + (T - 0x20) * 2); }
		const uint8* WalkScript(int32 I) const { return Exe.Ptr(Exe.U32(0x4487d8 + I * 4)); }

		// --- text ---
		// Raw glyph stream of string Index in FDTXT bank (0 = system, Stage+1 = dialogue).
		bool GetString(int32 Bank, int32 Index, TArray<int16>& Out) const;
		// Glyph index -> Unicode (from FD2Data/glyphmap.txt; produced by OCR over the font). A glyph that shares its character with
		// another one, or shows two characters, gets the private one U+E000 + index.
		FString GlyphChar(int32 Glyph) const;
		// Picture of a character: 16 rows of 2 bytes, highest bit left; Width = 8 or 16. Chinese uses the font of the original
		// (FDOTHER[4]), other languages FD2Data/fonts/font16.bin.
		const uint8* Glyph(TCHAR C, int32& Width) const;
		int32 TextWidth(const FString& S) const;
		// Plain-text rendering of a whole string (page / portrait breaks become newlines).
		FString PlainString(int32 Bank, int32 Index) const;
		// The string split at control codes, in the current language.
		void GetChunks(int32 Bank, int32 Index, TArray<FTextChunk>& Out) const;
		FString Plain(TCHAR C) const { const FString* S = Meant.Find(C); return S ? *S : FString::Chr(C); }   // for a font file
		// Number of glyphs of the original string.
		int32 Letters(int32 Bank, int32 Index) const;
		void SetLanguage(ELang L);
		ELang Language() const { return Lang; }
		bool HasTranslation(ELang L) const;
		int32 BankCount() const { return TextBanks.Num(); }
		int32 BankStringCount(int32 Bank) const
		{
			if (!TextBanks.IsValidIndex(Bank) || TextBanks[Bank].Num() < 2) return 0;
			return (int32)(TextBanks[Bank][0] | (TextBanks[Bank][1] << 8)) / 2;
		}

	private:
		bool LoadGlyphMap();
		void LoadLanguageFiles();
		FString Convert(const FString& S) const;
		bool bLoaded = false;
		ELang Lang = ELang::ZhHant;
		TMap<uint64, FString> Overrides;   // (bank<<40 | index<<16 | chunk) -> text
		TMap<TCHAR, TCHAR> T2S;            // traditional -> simplified
		FString GameDir;
		TArray<TArray<uint8>> TextBanks;
		TArray<FString> Glyphs;
		TMap<TCHAR, FString> Meant;   // of the letters from 0xE000 on: what the glyph shows
		TMap<TCHAR, int32> GlyphOf;        // character -> glyph of the original
		TArray<uint8> Font, Font16;
	};

	// Locate the original game directory: -FD2Data= command line, [FD2] DataDir in
	// DefaultGame.ini, then a few defaults.
	FString FindGameDir();
}
