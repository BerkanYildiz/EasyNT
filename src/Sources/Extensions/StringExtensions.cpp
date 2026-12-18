#include "../../Headers/EasyNT.h"

/// <summary>
/// Returns the number of characters in a string.
/// </summary>
/// <param name="InString">The string.</param>
SIZE_T RtlStringLength(CONST CHAR* InString)
{
	if (InString == nullptr)
		return 0;

	return __builtin_strlen(InString);
}

/// <summary>
/// Returns the number of characters in a string.
/// </summary>
/// <param name="InString">The string.</param>
SIZE_T RtlStringLength(CONST WCHAR* InString)
{
	if (InString == nullptr)
		return 0;
	
	return __builtin_wcslen(InString);
}

/// <summary>
/// Returns a value indicating whether the string is null or empty.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlStringNullOrEmpty(CONST CHAR* InString)
{
	if (InString == nullptr)
		return true;

	return InString[0] == '\0';
}

/// <summary>
/// Returns a value indicating whether the string is null or empty.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlStringNullOrEmpty(CONST WCHAR* InString)
{
	if (InString == nullptr)
		return true;

	return InString[0] == L'\0';
}

/// <summary>
/// Returns a value indicating whether the string is null or empty.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlAnsiStringNullOrEmpty(CONST ANSI_STRING* InString)
{
	if (InString == nullptr)
		return true;

	if (InString->Buffer == nullptr ||
		InString->Length == 0 ||
		InString->MaximumLength == 0)
		return true;

	return InString->Buffer[0] == '\0';
}

/// <summary>
/// Returns a value indicating whether the string is null or empty.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlUnicodeStringNullOrEmpty(CONST UNICODE_STRING* InString)
{
	if (InString == nullptr)
		return true;

	if (InString->Buffer == nullptr ||
		InString->Length == 0 ||
		InString->MaximumLength == 0)
		return true;

	return InString->Buffer[0] == L'\0';
}

/// <summary>
/// Returns a value indicating whether the string is null or empty or filled with white spaces.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlStringNullOrEmptyOrWhiteSpace(CONST CHAR* InString)
{
	if (RtlStringNullOrEmpty(InString))
		return true;

	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == '\0')
			return true;

		if (InString[I] == ' ')
			continue;
		
		return false;
	}
}

/// <summary>
/// Returns a value indicating whether the string is null or empty or filled with white spaces.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlStringNullOrEmptyOrWhiteSpace(CONST WCHAR* InString)
{
	if (RtlStringNullOrEmpty(InString))
		return true;

	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == L'\0')
			return true;

		if (InString[I] == L' ')
			continue;
		
		return false;
	}
}

/// <summary>
/// Returns a value indicating whether the string is null or empty or filled with white spaces.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlAnsiStringNullOrEmptyOrWhiteSpace(CONST ANSI_STRING* InString)
{
	if (RtlAnsiStringNullOrEmpty(InString))
		return true;

	for (SIZE_T I = 0; I < InString->Length; I++)
	{
		if (InString->Buffer[I] == ' ')
			continue;

		return false;
	}

	return true;
}

/// <summary>
/// Returns a value indicating whether the string is null or empty or filled with white spaces.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlUnicodeStringNullOrEmptyOrWhiteSpace(CONST UNICODE_STRING* InString)
{
	if (RtlUnicodeStringNullOrEmpty(InString))
		return true;

	//
	// UNICODE_STRING::Length is measured in bytes; Buffer[] is indexed in
	// WCHARs. The old `I < InString->Length` loop ran twice the needed
	// iterations and read past the valid wide characters into the
	// trailing bytes of the string (and potentially past MaximumLength,
	// since Length <= MaximumLength is the only guarantee), which could
	// return false for a trailing-garbage string that is actually all
	// whitespace, or read uninitialised slack space.
	//

	for (SIZE_T I = 0; I < InString->Length / sizeof(WCHAR); I++)
	{
		if (InString->Buffer[I] == L' ')
			continue;

		return false;
	}

	return true;
}

/// <summary>
/// Converts the specified character to lowercase.
/// </summary>
/// <param name="InCharacter">The character.</param>
CHAR RtlDowncaseChar(CONST CHAR InCharacter)
{
	if (InCharacter >= 'A' && InCharacter <= 'Z')
		return InCharacter + 'a' - 'A';

	return InCharacter;
}

/// <summary>
/// Converts the specified character to uppercase.
/// </summary>
/// <param name="InCharacter">The character.</param>
CHAR RtlUpcaseChar(CONST CHAR InCharacter)
{
	if (InCharacter >= 'a' && InCharacter <= 'z')
		return InCharacter - 'a' + 'A';

	return InCharacter;
}

/// <summary>
/// Converts the specified unicode character to lowercase.
/// </summary>
/// <param name="InCharacter">The character.</param>
WCHAR RtlDowncaseChar(CONST WCHAR InCharacter)
{
#if (NTDDI_VERSION < NTDDI_WINXP)
	return RtlDowncaseUnicodeChar(InCharacter);
#else
	if (InCharacter >= L'A' && InCharacter <= L'Z')
		return InCharacter + L'a' - L'A';

	return InCharacter;
#endif
}

/// <summary>
/// Converts the specified unicode character to uppercase.
/// </summary>
/// <param name="InCharacter">The character.</param>
WCHAR RtlUpcaseChar(CONST WCHAR InCharacter)
{
#if (NTDDI_VERSION < NTDDI_WIN2K)
	return RtlUpcaseUnicodeChar(InCharacter);
#else
	
	if (InCharacter >= L'a' && InCharacter <= L'z')
		return InCharacter - L'a' + L'A';

	return InCharacter;
#endif
}

/// <summary>
/// Converts the specified string to lowercase.
/// </summary>
/// <param name="InString">The string.</param>
VOID RtlDowncaseString(CHAR* InString)
{
	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == '\0')
			return;

		InString[I] = RtlDowncaseChar(InString[I]);
	}
}

/// <summary>
/// Converts the specified string to uppercase.
/// </summary>
/// <param name="InString">The string.</param>
VOID RtlUpcaseString(CHAR* InString)
{
	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == '\0')
			return;

		InString[I] = RtlUpcaseChar(InString[I]);
	}
}

/// <summary>
/// Converts the specified string to lowercase.
/// </summary>
/// <param name="InString">The string.</param>
VOID RtlDowncaseString(WCHAR* InString)
{
	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == L'\0')
			return;

		InString[I] = RtlDowncaseUnicodeChar(InString[I]);
	}
}

/// <summary>
/// Converts the specified string to uppercase.
/// </summary>
/// <param name="InString">The string.</param>
VOID RtlUpcaseString(WCHAR* InString)
{
	for (SIZE_T I = 0;; I++)
	{
		if (InString[I] == L'\0')
			return;

		InString[I] = RtlUpcaseUnicodeChar(InString[I]);
	}
}

/// <summary>
/// Returns a value indicating whether two strings are equal.
/// </summary>
/// <param name="InLeftString">The left string.</param>
/// <param name="InRightString">The right string.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlEqualString(CONST CHAR* InLeftString, CONST CHAR* InRightString, BOOLEAN InCaseInsensitive)
{
	STRING LeftString;
	RtlInitAnsiString(&LeftString, InLeftString);

	STRING RightString;
	RtlInitAnsiString(&RightString, InRightString);
	
	return RtlEqualString(&LeftString, &RightString, InCaseInsensitive);
}

/// <summary>
/// Returns a value indicating whether two strings are equal.
/// </summary>
/// <param name="InLeftString">The left string.</param>
/// <param name="InRightString">The right string.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlEqualString(CONST WCHAR* InLeftString, CONST WCHAR* InRightString, BOOLEAN InCaseInsensitive)
{
	UNICODE_STRING LeftString;
	RtlInitUnicodeString(&LeftString, InLeftString);

	UNICODE_STRING RightString;
	RtlInitUnicodeString(&RightString, InRightString);

	return RtlEqualUnicodeString(&LeftString, &RightString, InCaseInsensitive);
}

/// <summary>
/// Returns a value indicating whether two strings are equal.
/// </summary>
/// <param name="InLeftString">The left string.</param>
/// <param name="InRightString">The right string.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlEqualString(CONST CHAR* InLeftString, CONST WCHAR* InRightString, BOOLEAN InCaseInsensitive)
{
	STRING LeftStringToConvert;
	RtlInitAnsiString(&LeftStringToConvert, InLeftString);

	//
	// RtlAnsiStringToUnicodeString can fail (allocation failure or
	// characters outside the current OEM codepage). The old code ignored
	// the return and handed an uninitialised UNICODE_STRING to
	// RtlEqualUnicodeString, which would dereference LeftString.Buffer -
	// typically NULL on failure, so a hard fault.
	//

	UNICODE_STRING LeftString;

	if (NT_ERROR(RtlAnsiStringToUnicodeString(&LeftString, &LeftStringToConvert, TRUE)))
		return FALSE;

	UNICODE_STRING RightString;
	RtlInitUnicodeString(&RightString, InRightString);

	auto const Result = RtlEqualUnicodeString(&LeftString, &RightString, InCaseInsensitive);
	RtlFreeUnicodeString(&LeftString);
	return Result;
}

/// <summary>
/// Returns a value indicating whether two strings are equal.
/// </summary>
/// <param name="InLeftString">The left string.</param>
/// <param name="InRightString">The right string.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlEqualString(CONST WCHAR* InLeftString, CONST CHAR* InRightString, BOOLEAN InCaseInsensitive)
{
	UNICODE_STRING LeftString;
	RtlInitUnicodeString(&LeftString, InLeftString);

	STRING RightStringToConvert;
	RtlInitAnsiString(&RightStringToConvert, InRightString);

	//
	// See the mirror-image CHAR*/WCHAR* overload: an unchecked
	// RtlAnsiStringToUnicodeString failure left RightString.Buffer
	// NULL and the subsequent equality check would hard fault on it.
	//

	UNICODE_STRING RightString;

	if (NT_ERROR(RtlAnsiStringToUnicodeString(&RightString, &RightStringToConvert, TRUE)))
		return FALSE;

	auto const Result = RtlEqualUnicodeString(&LeftString, &RightString, InCaseInsensitive);
	RtlFreeUnicodeString(&RightString);
	return Result;
}

/// <summary>
/// Searches a partial string from a bigger string and return a pointer to it.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedString">The string to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
CHAR* RtlFindString(CONST CHAR* InString, CONST CHAR* InSearchedString, BOOLEAN InCaseInsensitive)
{
	if (InCaseInsensitive)
	{
		//
		// Null-terminate both copies before handing them to strstr - the old
		// code copied StringLength bytes into a (StringLength + 1)-byte
		// allocation and never wrote the trailing zero, so strstr walked
		// past the buffer. Also actually downcase them, since the whole
		// point of the Lowercase* locals was case-insensitive comparison;
		// without the RtlDowncaseString calls, the branch behaved exactly
		// like the case-sensitive one.
		//

		SIZE_T StringLength = RtlStringLength(InString);
		CHAR* LowercaseString = (CHAR*) ExAllocatePool(NonPagedPoolNx, StringLength + sizeof(CHAR));

		if (LowercaseString == nullptr)
			return nullptr;

		RtlCopyMemory(LowercaseString, InString, StringLength);
		LowercaseString[StringLength] = '\0';
		RtlDowncaseString(LowercaseString);

		SIZE_T SubstringLength = RtlStringLength(InSearchedString);
		CHAR* LowercaseSubstring = (CHAR*) ExAllocatePool(NonPagedPoolNx, SubstringLength + sizeof(CHAR));

		if (LowercaseSubstring == nullptr)
		{
			ExFreePool(LowercaseString);
			return nullptr;
		}

		RtlCopyMemory(LowercaseSubstring, InSearchedString, SubstringLength);
		LowercaseSubstring[SubstringLength] = '\0';
		RtlDowncaseString(LowercaseSubstring);

		CHAR* Result = strstr(LowercaseString, LowercaseSubstring);

		if (Result != nullptr)
		{
			SIZE_T OffsetToSubstring = (SIZE_T) RtlSubOffsetFromPointer(Result, LowercaseString);
			Result = (CHAR*) RtlAddOffsetToPointer(InString, OffsetToSubstring);
		}

		ExFreePool(LowercaseSubstring);
		ExFreePool(LowercaseString);
		return Result;
	}

	return (CHAR*) strstr(InString, InSearchedString);
}

/// <summary>
/// Searches a partial string from a bigger string and return a pointer to it.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedString">The string to find.</param>
/// <param name="InCaseInsensitive">The string to find.</param>
WCHAR* RtlFindString(CONST WCHAR* InString, CONST WCHAR* InSearchedString, BOOLEAN InCaseInsensitive)
{
	if (InCaseInsensitive)
	{
		//
		// RtlStringLength returns the WCHAR count, so the byte allocation
		// needs StringLength * sizeof(WCHAR) + sizeof(WCHAR) and the copy
		// needs StringLength * sizeof(WCHAR); the old code passed the
		// character count as both the allocation footer and the memcpy
		// length, so half of the wide string was never copied and wcsstr
		// read past the undersized buffer. Also actually downcase the
		// copies, since the branch was silently case-sensitive before.
		//

		SIZE_T StringLength = RtlStringLength(InString);
		SIZE_T StringBytes = StringLength * sizeof(WCHAR);
		WCHAR* LowercaseString = (WCHAR*) ExAllocatePool(NonPagedPoolNx, StringBytes + sizeof(WCHAR));

		if (LowercaseString == nullptr)
			return nullptr;

		RtlCopyMemory(LowercaseString, InString, StringBytes);
		LowercaseString[StringLength] = L'\0';
		RtlDowncaseString(LowercaseString);

		SIZE_T SubstringLength = RtlStringLength(InSearchedString);
		SIZE_T SubstringBytes = SubstringLength * sizeof(WCHAR);
		WCHAR* LowercaseSubstring = (WCHAR*) ExAllocatePool(NonPagedPoolNx, SubstringBytes + sizeof(WCHAR));

		if (LowercaseSubstring == nullptr)
		{
			ExFreePool(LowercaseString);
			return nullptr;
		}

		RtlCopyMemory(LowercaseSubstring, InSearchedString, SubstringBytes);
		LowercaseSubstring[SubstringLength] = L'\0';
		RtlDowncaseString(LowercaseSubstring);

		WCHAR* Result = wcsstr(LowercaseString, LowercaseSubstring);

		if (Result != nullptr)
		{
			SIZE_T OffsetToSubstring = (SIZE_T) RtlSubOffsetFromPointer(Result, LowercaseString);
			Result = (WCHAR*) RtlAddOffsetToPointer(InString, OffsetToSubstring);
		}

		ExFreePool(LowercaseSubstring);
		ExFreePool(LowercaseString);
		return Result;
	}

	return (WCHAR*) wcsstr(InString, InSearchedString);
}

/// <summary>
/// Returns a value indicating whether a string contains a substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedString">The string to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlStringContains(CONST CHAR* InString, CONST CHAR* InSearchedString, BOOLEAN InCaseInsensitive)
{
	return RtlFindString(InString, InSearchedString, InCaseInsensitive) != nullptr;
}

/// <summary>
/// Returns a value indicating whether a string contains a substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedString">The string to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlStringContains(CONST WCHAR* InString, CONST WCHAR* InSearchedString, BOOLEAN InCaseInsensitive)
{
	return RtlFindString(InString, InSearchedString, InCaseInsensitive) != nullptr;
}

/// <summary>
/// Returns a value indicating whether a string contains a specific character.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedCharacter">The character to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of the character or not.</param>
BOOLEAN RtlStringContains(CONST CHAR* InString, CHAR InSearchedCharacter, BOOLEAN InCaseInsensitive)
{
	//
	// The previous body always downcased both operands, so the
	// InCaseInsensitive argument was ignored: a case-sensitive caller
	// still got "a" matching "A". Honour the flag now.
	//

	auto const StringLength = RtlStringLength(InString);
	CONST CHAR SearchedCharacter = InCaseInsensitive ? RtlDowncaseChar(InSearchedCharacter) : InSearchedCharacter;

	for (SIZE_T I = 0; I < StringLength; I++)
	{
		CONST CHAR CurrentCharacter = InCaseInsensitive ? RtlDowncaseChar(InString[I]) : InString[I];

		if (CurrentCharacter == SearchedCharacter)
			return TRUE;
	}

	return FALSE;
}

/// <summary>
/// Returns a value indicating whether a string contains a specific character.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSearchedCharacter">The character to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of the character or not.</param>
BOOLEAN RtlStringContains(CONST WCHAR* InString, WCHAR InSearchedCharacter, BOOLEAN InCaseInsensitive)
{
	//
	// Mirror of the CHAR overload: honour InCaseInsensitive rather than
	// always downcasing both sides.
	//

	auto const StringLength = RtlStringLength(InString);
	CONST WCHAR SearchedCharacter = InCaseInsensitive ? RtlDowncaseChar(InSearchedCharacter) : InSearchedCharacter;

	for (SIZE_T I = 0; I < StringLength; I++)
	{
		CONST WCHAR CurrentCharacter = InCaseInsensitive ? RtlDowncaseChar(InString[I]) : InString[I];

		if (CurrentCharacter == SearchedCharacter)
			return TRUE;
	}

	return FALSE;
}

/// <summary>
/// Returns a value indicating whether the string starts with the substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSubstring">The substring to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlStringStartsWith(CONST CHAR* InString, CONST CHAR* InSubstring, BOOLEAN InCaseInsensitive)
{
	//
	// RtlFindString returns nullptr for "not found", which compared equal to
	// a nullptr InString and reported a match for any substring.
	//

	if (InString == nullptr || InSubstring == nullptr)
		return FALSE;

	return RtlFindString(InString, InSubstring, InCaseInsensitive) == InString;
}

/// <summary>
/// Returns a value indicating whether the string starts with the substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSubstring">The substring to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlStringStartsWith(CONST WCHAR* InString, CONST WCHAR* InSubstring, BOOLEAN InCaseInsensitive)
{
	if (InString == nullptr || InSubstring == nullptr)
		return FALSE;

	return RtlFindString(InString, InSubstring, InCaseInsensitive) == InString;
}

/// <summary>
/// Returns a value indicating whether the string starts with the substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSubstring">The substring to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlAnsiStringStartsWith(CONST ANSI_STRING* InString, CONST CHAR* InSubstring, BOOLEAN InCaseInsensitive)
{
	//
	// ANSI_STRING::Buffer is counted by Length and is neither guaranteed to
	// be null-terminated nor non-NULL, so it must not go through
	// RtlFindString (strstr), which read past Length - matching characters
	// outside the string or faulting past the allocation.
	//

	if (InString == nullptr || InSubstring == nullptr)
		return FALSE;

	CONST SIZE_T StringLength = InString->Buffer != nullptr ? InString->Length / sizeof(CHAR) : 0;
	CONST SIZE_T SubstringLength = RtlStringLength(InSubstring);

	if (SubstringLength > StringLength)
		return FALSE;

	for (SIZE_T I = 0; I < SubstringLength; I++)
	{
		CONST CHAR LeftCharacter = InCaseInsensitive ? RtlDowncaseChar(InString->Buffer[I]) : InString->Buffer[I];
		CONST CHAR RightCharacter = InCaseInsensitive ? RtlDowncaseChar(InSubstring[I]) : InSubstring[I];

		if (LeftCharacter != RightCharacter)
			return FALSE;
	}

	return TRUE;
}

/// <summary>
/// Returns a value indicating whether the string starts with the substring.
/// </summary>
/// <param name="InString">The string.</param>
/// <param name="InSubstring">The substring to find.</param>
/// <param name="InCaseInsensitive">Whether to check the casing of every characters or not.</param>
BOOLEAN RtlUnicodeStringStartsWith(CONST UNICODE_STRING* InString, CONST WCHAR* InSubstring, BOOLEAN InCaseInsensitive)
{
	//
	// See RtlAnsiStringStartsWith: compare within Length (a byte count)
	// instead of treating the counted buffer as null-terminated. Fold with
	// RtlDowncaseUnicodeChar, as the RtlFindString path used to.
	//

	if (InString == nullptr || InSubstring == nullptr)
		return FALSE;

	CONST SIZE_T StringLength = InString->Buffer != nullptr ? InString->Length / sizeof(WCHAR) : 0;
	CONST SIZE_T SubstringLength = RtlStringLength(InSubstring);

	if (SubstringLength > StringLength)
		return FALSE;

	for (SIZE_T I = 0; I < SubstringLength; I++)
	{
		CONST WCHAR LeftCharacter = InCaseInsensitive ? RtlDowncaseUnicodeChar(InString->Buffer[I]) : InString->Buffer[I];
		CONST WCHAR RightCharacter = InCaseInsensitive ? RtlDowncaseUnicodeChar(InSubstring[I]) : InSubstring[I];

		if (LeftCharacter != RightCharacter)
			return FALSE;
	}

	return TRUE;
}

/// <summary>
/// Returns a value indicating whether the string is valid.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlVerifyAnsiString(CONST ANSI_STRING* InString)
{
	//
	// ANSI_STRING::Length is a byte count where every byte is one CHAR,
	// so an odd Length is perfectly valid. The old parity checks were a
	// copy-paste from RtlVerifyUnicodeString (where each WCHAR is two
	// bytes) and rejected ordinary strings of odd length.
	//

	if (InString == nullptr ||
		InString->Buffer == nullptr ||
		InString->Length > InString->MaximumLength)
	{
		return false;
	}

	return true;
}

/// <summary>
/// Returns a value indicating whether the string is valid.
/// </summary>
/// <param name="InString">The string.</param>
BOOLEAN RtlVerifyUnicodeString(CONST UNICODE_STRING* InString)
{
	if (InString == nullptr ||
		InString->Buffer == nullptr ||
		InString->Length % 2 != 0 ||
		InString->MaximumLength % 2 != 0 ||
		InString->Length > InString->MaximumLength)
	{
		return false;
	}

	return true;
}
