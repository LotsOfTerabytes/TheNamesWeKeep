// The Names We Keep: unofficial fan concept. Stable 64-bit line ID hash for the line database (US-AUD-02).
#pragma once

#include "CoreMinimal.h"

/**
 * Line IDs are `<context>_<speaker>_<sequence>` in lower-case ASCII (`p01_nell_0010`). The runtime index keys every
 * line by FNV-1a 64 over the ID's bytes, folded to lower case, so the C++ importer, the Node reference tools and the
 * runtime all compute the same value without a table. Zero is reserved for "no line"; a chunk refuses any ID that
 * hashes to zero or collides with another ID (`FTNWKLineChunk::Finalize`).
 *
 * Reference vectors (also asserted by `TNWK.Dialogue.Lines.Hash`): "" -> 0xcbf29ce484222325,
 * "a" -> 0xaf63dc4c8601ec8c, "p01_nell_0010" -> 0xc5308a5e96ee3f04.
 */
namespace TNWKLineHash
{
    inline constexpr uint64 OffsetBasis = 0xcbf29ce484222325ull;
    inline constexpr uint64 Prime = 0x100000001b3ull;

    /** Hashes one byte into a running FNV-1a 64 value. */
    FORCEINLINE uint64 Step(uint64 Hash, uint32 Byte)
    {
        return (Hash ^ static_cast<uint64>(Byte & 0xFFu)) * Prime;
    }

    /**
     * Hash of a line ID. ASCII letters fold to lower case. Any other character is hashed as its UTF-8 bytes (one
     * UTF-16 code unit at a time) so the value is defined, but `IsValidLineId` rejects such IDs at import.
     */
    inline uint64 Hash(FStringView LineId)
    {
        uint64 Result = OffsetBasis;
        for (const TCHAR Char : LineId)
        {
            uint32 Unit = static_cast<uint32>(Char) & 0xFFFFu;
            if (Unit >= 'A' && Unit <= 'Z')
            {
                Unit += 'a' - 'A';
            }

            if (Unit < 0x80u)
            {
                Result = Step(Result, Unit);
            }
            else if (Unit < 0x800u)
            {
                Result = Step(Result, 0xC0u | (Unit >> 6));
                Result = Step(Result, 0x80u | (Unit & 0x3Fu));
            }
            else
            {
                Result = Step(Result, 0xE0u | (Unit >> 12));
                Result = Step(Result, 0x80u | ((Unit >> 6) & 0x3Fu));
                Result = Step(Result, 0x80u | (Unit & 0x3Fu));
            }
        }
        return Result;
    }

    /** Hash of an FName line ID without a heap allocation for IDs up to 128 characters. */
    inline uint64 Hash(FName LineId)
    {
        if (LineId.IsNone())
        {
            return 0;
        }
        TStringBuilder<128> Builder;
        LineId.AppendString(Builder);
        return Hash(Builder.ToView());
    }

    /** True for a non-empty ID of lower-case ASCII letters, digits and underscores (the importer's lint rule). */
    inline bool IsValidLineId(FStringView LineId)
    {
        if (LineId.IsEmpty())
        {
            return false;
        }
        for (const TCHAR Char : LineId)
        {
            const bool bLower = Char >= TEXT('a') && Char <= TEXT('z');
            const bool bDigit = Char >= TEXT('0') && Char <= TEXT('9');
            if (!bLower && !bDigit && Char != TEXT('_'))
            {
                return false;
            }
        }
        return true;
    }
}
