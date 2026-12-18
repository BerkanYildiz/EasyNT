#include "../../Headers/EasyNT.h"

/// <summary>
/// Searches for a certain pattern inside the given memory range.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InSize">The size of the region in bytes.</param>
/// <param name="InSignature">The signature.</param>
/// <param name="OutResult">The result.</param>
NTSTATUS CkTryFindPattern(CONST PVOID InBaseAddress, SIZE_T InSize, CONST CHAR* InSignature, OPTIONAL OUT PVOID* OutResult)
{
	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InSize == 0)
		return STATUS_INVALID_PARAMETER_2;

	if (InSignature == nullptr)
		return STATUS_INVALID_PARAMETER_3;

	// 
	// Setup the scan structures.
	// 

	struct SIGNATURE_ENTRY
	{
		UINT8 Value;
		BOOLEAN IsWildcard;
	};

	SIGNATURE_ENTRY SignatureBytes[128];
	RtlZeroMemory(&SignatureBytes[0], sizeof(SignatureBytes));

	// 
	// Parse the signature according to the IDA format.
	// 

	SIZE_T SignatureLength = 0;
	SIZE_T SignatureStep = 0;
	
	while (InSignature[SignatureStep])
	{
		switch (InSignature[SignatureStep])
		{
			case ' ':
			case '-':
			{
				SignatureStep += sizeof(char) * 1;
				break;
			}

			case '?':
			{
				//
				// Bounded against the fixed-size SignatureBytes[] stack buffer so
				// an overlong signature cannot overflow it; the value that just
				// grew SignatureLength above the array size becomes our refusal
				// path instead of a stack smash.
				//

				if (SignatureLength >= ARRAYSIZE(SignatureBytes))
					return STATUS_BUFFER_OVERFLOW;

				auto* Entry = &SignatureBytes[SignatureLength++];
				Entry->Value = 0x00;
				Entry->IsWildcard = TRUE;

				if (InSignature[SignatureStep + 1] == '?')
					SignatureStep += 2;
				else
					SignatureStep += 1;

				break;
			}

			default:
			{
				if (SignatureLength >= ARRAYSIZE(SignatureBytes))
					return STATUS_BUFFER_OVERFLOW;

				//
				// A byte token is exactly two hex digits. A lone trailing digit
				// ("48 8B 5") used to step over the terminator below and keep
				// parsing whatever followed the string; a lone digit mid-string
				// ("48 8 90") silently swallowed the separator as a nibble.
				//

				auto const IsHexadecimalDigit = [] (CHAR InCharacter) -> bool
				{
					return (InCharacter >= '0' && InCharacter <= '9') ||
						   (InCharacter >= 'a' && InCharacter <= 'f') ||
						   (InCharacter >= 'A' && InCharacter <= 'F');
				};

				if (!IsHexadecimalDigit(InSignature[SignatureStep]) ||
					!IsHexadecimalDigit(InSignature[SignatureStep + 1]))
					return STATUS_INVALID_PARAMETER_3;

				auto* Entry = &SignatureBytes[SignatureLength++];
				Entry->Value = CkHexadecimalStringToByte(&InSignature[SignatureStep]);
				Entry->IsWildcard = FALSE;

				SignatureStep += 2;
				break;
			}
		}
	}

	//
	// The signature cannot be bigger than the region of memory we are about to scan.
	// Also refuse the empty-signature case so the loop below cannot return a
	// spurious match on the very first byte of the region.
	//

	if (SignatureLength == 0)
		return STATUS_INVALID_PARAMETER_3;

	if (InSize < SignatureLength)
		return STATUS_ARRAY_BOUNDS_EXCEEDED;

	//
	// Loop through the memory region. The last valid starting offset is
	// InSize - SignatureLength; a strict `X <` loop would stop one short and
	// miss a pattern that sits at the very end of the region.
	//

	for (SIZE_T X = 0; X <= InSize - SignatureLength; X++)
	{
		// 
		// Search for the pattern.
		// 

		for (SIZE_T Y = 0; Y < SignatureLength; Y++)
		{
			auto* const Entry = &SignatureBytes[Y];

			// 
			// Check if the bytes matches.
			//
			
			if (Entry->IsWildcard == FALSE)
			{
				auto const Value = *(UINT8*) RtlAddOffsetToPointer(InBaseAddress, X + Y);

				if (Value != Entry->Value)
					break;
			}

			// 
			// If this was the last byte for the scan...
			// 
			
			if (Y == SignatureLength - 1)
			{
				if (OutResult != nullptr)
					*OutResult = RtlAddOffsetToPointer(InBaseAddress, X);

				return STATUS_SUCCESS;
			}
		}
	}

	return STATUS_NOT_FOUND;
}

/// <summary>
/// Searches for a successive pattern of a specific padding byte in the given memory range.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InSize">The size of the region in bytes.</param>
/// <param name="InPaddingByte">The padding byte.</param>
/// <param name="InPaddingLength">The padding length.</param>
/// <param name="OutResult">The result.</param>
NTSTATUS CkTryFindPadding(CONST PVOID InBaseAddress, SIZE_T InSize, UINT8 InPaddingByte, SIZE_T InPaddingLength, OPTIONAL OUT PVOID* OutResult)
{
	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InSize == 0)
		return STATUS_INVALID_PARAMETER_2;

	if (InPaddingLength == 0)
		return STATUS_INVALID_PARAMETER_4;

	// 
	// The padding cannot be bigger than the region of memory we are about to scan.
	// 

	if (InSize < InPaddingLength)
		return STATUS_ARRAY_BOUNDS_EXCEEDED;

	//
	// Loop through the memory region. The last valid starting offset is
	// InSize - InPaddingLength; a strict `X <` loop would stop one short and
	// miss a padding run that ends on the very last byte of the region.
	//

	for (SIZE_T X = 0; X <= InSize - InPaddingLength; X++)
	{
		//
		// Search for the padding.
		//

		for (SIZE_T Y = 0; Y < InPaddingLength; Y++)
		{
			//
			// Check if the bytes matches.
			//

			const auto CurrentByte = *(UINT8*) RtlAddOffsetToPointer(InBaseAddress, X + Y);

			if (CurrentByte != InPaddingByte)
				break;

			//
			// If this was the last byte for the scan...
			//

			if (Y == InPaddingLength - 1)
			{
				if (OutResult != nullptr)
					*OutResult = RtlAddOffsetToPointer(InBaseAddress, X);

				return STATUS_SUCCESS;
			}
		}
	}

	return STATUS_NOT_FOUND;
}

/// <summary>
/// Searches for a successive pattern of a specific padding byte in the given memory range, starting from the end.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InSize">The size of the region in bytes.</param>
/// <param name="InPaddingByte">The padding byte.</param>
/// <param name="InPaddingLength">The padding length.</param>
/// <param name="OutResult">The result.</param>
NTSTATUS CkTryFindPaddingFromEnd(CONST PVOID InBaseAddress, SIZE_T InSize, UINT8 InPaddingByte, SIZE_T InPaddingLength, OPTIONAL OUT PVOID* OutResult)
{
	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InSize == 0)
		return STATUS_INVALID_PARAMETER_2;

	if (InPaddingLength == 0)
		return STATUS_INVALID_PARAMETER_4;

	// 
	// The padding cannot be bigger than the region of memory we are about to scan.
	// 

	if (InSize < InPaddingLength)
		return STATUS_ARRAY_BOUNDS_EXCEEDED;

	//
	// Loop through the memory region. SIZE_T is unsigned, so iterating with a
	// plain `X > 0` post-decrement would never visit X == 0 and miss a padding
	// run that sits at the very start of the region. Use the (start + 1)
	// / X-- idiom so the loop body sees X in [0, InSize - InPaddingLength].
	//

	for (SIZE_T X = InSize - InPaddingLength + 1; X-- > 0; )
	{
		// 
		// Search for the padding.
		// 

		for (SIZE_T Y = 0; Y < InPaddingLength; Y++)
		{
			// 
			// Check if the bytes matches.
			// 

			const auto CurrentByte = *(UINT8*) RtlAddOffsetToPointer(InBaseAddress, X + Y);

			if (CurrentByte != InPaddingByte)
				break;

			// 
			// If this was the last byte for the scan...
			// 
			
			if (Y == InPaddingLength - 1)
			{
				if (OutResult != nullptr)
					*OutResult = RtlAddOffsetToPointer(InBaseAddress, X);

				return STATUS_SUCCESS;
			}
		}
	}

	return STATUS_NOT_FOUND;
}

/// <summary>
/// Searches for a certain pattern inside the given module's executable sections.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InSignature">The signature.</param>
/// <param name="OutResult">The signature scan result.</param>
NTSTATUS CkTryFindPatternInModuleExecutableSections(CONST PVOID InBaseAddress, CONST CHAR* InSignature, OPTIONAL OUT PVOID* OutResult)
{
	NTSTATUS Status;

	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InSignature == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	// 
	// Setup the scan context.
	// 

	struct SCAN_CONTEXT
	{
		PVOID BaseAddress;
		CONST CHAR* Signature;
		PVOID Result;
	};

	SCAN_CONTEXT ScanContext;
	ScanContext.BaseAddress = InBaseAddress;
	ScanContext.Signature = InSignature;
	ScanContext.Result = nullptr;

	// 
	// Enumerate the sections of the module.
	// 

	Status = RtlEnumerateModuleSections<SCAN_CONTEXT*>(InBaseAddress, &ScanContext, [] (ULONG InIndex, IMAGE_SECTION_HEADER* InSectionHeader, SCAN_CONTEXT* InContext) -> bool
	{
		// 
		// Parse the section's characteristics.
		// 

		auto Executable	 = (InSectionHeader->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
		auto Readable	 = (InSectionHeader->Characteristics & IMAGE_SCN_MEM_READ) != 0;
		auto Writable	 = (InSectionHeader->Characteristics & IMAGE_SCN_MEM_WRITE) != 0;
		auto Discardable = (InSectionHeader->Characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0;
		auto ContainCode = (InSectionHeader->Characteristics & IMAGE_SCN_CNT_CODE) != 0;

		// 
		// Discardable sections are not mapped.
		// 

		if (Discardable)
			return FALSE;

		// 
		// Check if the section is executable or contains code.
		// 

		if (!Executable && !ContainCode)
			return FALSE;

		// 
		// Verify the validity of the address.
		// 

		auto* SectionData = RtlAddOffsetToPointer(InContext->BaseAddress, InSectionHeader->VirtualAddress);

		if (!MmIsAddressValid(SectionData))
			return FALSE;

		// 
		// Scan this section.
		// 

		return NT_SUCCESS(CkTryFindPattern(SectionData, InSectionHeader->Misc.VirtualSize, InContext->Signature, &InContext->Result));
	});

	// 
	// Return the resulting address.
	// 

	if (OutResult != nullptr)
		*OutResult = ScanContext.Result;

	//
	// A malformed image used to be reported as STATUS_NOT_FOUND, which a
	// caller could not tell apart from the pattern simply being absent.
	//

	if (!NT_SUCCESS(Status))
		return Status;

	return ScanContext.Result != nullptr ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}
