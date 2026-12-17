// The Names We Keep: unofficial fan concept. Narrative systems (US-NAR-03).
// SHA-256 (FIPS 180-4) for save checksums. Core has no SHA-256; this plain implementation keeps the save
// code portable (a Windows CNG or UE6 replacement only touches this file). Not used for security.

#pragma once

#include "CoreMinimal.h"

struct FStorySha256
{
	/** Lowercase hex digest of the bytes. */
	static FString HexDigest(const uint8* Data, int64 Length);

	/** Lowercase hex digest of the string's UTF-8 bytes, as Node's crypto.createHash('sha256').update(text). */
	static FString HexDigestUtf8(const FString& Text);
};
