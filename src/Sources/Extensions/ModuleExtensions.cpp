#include "../../Headers/EasyNT.h"

/// <summary>
/// Gets information about every modules loaded into the given process.
/// </summary>
/// <param name="InProcess">The process.</param>
/// <param name="OutModuleEntries">The modules.</param>
/// <param name="OutNumberOfModules">The number of modules.</param>
NTSTATUS PsGetProcessModules(CONST PEPROCESS InProcess, OUT RTL_PROCESS_MODULE_INFORMATION** OutModuleEntries, OUT ULONG* OutNumberOfModules)
{
	NTSTATUS Status = { };

	// 
	// Verify the passed parameters.
	// 

	if (InProcess == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (OutModuleEntries == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	if (OutNumberOfModules == nullptr)
		return STATUS_INVALID_PARAMETER_3;

	// 
	// The system process uses a different list.
	// 

	if (InProcess == PsInitialSystemProcess)
	{
		// 
		// Retrieve the name of the process with the given PID.
		// 

	    PVOID Buffer = nullptr;
		ULONG BufferLength = 0;
		Status = ZwQuerySystemInformation(SystemModuleInformation, Buffer, BufferLength, &BufferLength);

		while (Status == STATUS_BUFFER_TOO_SMALL ||
			   Status == STATUS_INFO_LENGTH_MISMATCH)
		{
			// 
			// Round the buffer's length up.
			// 

			BufferLength = PAGE_ROUND_UP(BufferLength);

			// 
			// Allocate memory for the system modules.
			// 

			if (Buffer != nullptr)
			{
	            CkFreePool(Buffer);
				Buffer = nullptr;
			}
			
			Buffer = CkAllocatePool(NonPagedPoolNx, BufferLength);

			if (Buffer == nullptr)
			{
	            Status = STATUS_INSUFFICIENT_RESOURCES;
	            break;
			}

			// 
			// Attempt to retrieve the system modules again.
			// 

			Status = ZwQuerySystemInformation(SystemModuleInformation, Buffer, BufferLength, &BufferLength);
		}

		// 
		// If we encountered any errors...
		// 

		if (NT_ERROR(Status))
		{
	        if (Buffer != nullptr)
	            CkFreePool(Buffer);
			
	        return Status;
		}

		// 
		// Allocate memory for the output.
		// 
		
		RTL_PROCESS_MODULES* ProcessModules = (RTL_PROCESS_MODULES*) Buffer;
		RTL_PROCESS_MODULE_INFORMATION* ModuleEntries = (RTL_PROCESS_MODULE_INFORMATION*) CkAllocatePool(NonPagedPoolNx, ProcessModules->NumberOfModules * sizeof(RTL_PROCESS_MODULE_INFORMATION));

		if (ModuleEntries == nullptr)
		{
			if (Buffer != nullptr)
				CkFreePool(Buffer);

			return STATUS_INSUFFICIENT_RESOURCES;
		}

		// 
		// Copy the modules information to the buffer we've just allocated.
		// 

		for (ULONG I = 0; I < ProcessModules->NumberOfModules; I++)
		{
			RtlCopyMemory(&ModuleEntries[I], &ProcessModules->Modules[I], sizeof(RTL_PROCESS_MODULE_INFORMATION));
		}
		
		// 
		// Return the results.
		// 

		*OutModuleEntries = ModuleEntries;
		*OutNumberOfModules = ProcessModules->NumberOfModules;

		CkFreePool(Buffer);
		return STATUS_SUCCESS;
	}

	// 
	// Retrieve the process environment block.
	// 

	PEB* Peb = (PEB*) PsGetProcessPeb(InProcess);

	if (Peb == nullptr)
		return STATUS_PROCESS_IS_PROTECTED;

	//
	// Attach to the target process.
	//

	KAPC_STATE ApcState = { };
	KeStackAttachProcess(InProcess, &ApcState);

	//
	// Peb->Ldr is populated by ntdll after the process starts; a very
	// young process (still inside Ki/Ps startup) or one that just had
	// its Ldr torn down presents a NULL loader data pointer, which the
	// subsequent list walk would then dereference inside the attached
	// context and bugcheck.
	//

	if (Peb->Ldr == nullptr)
	{
		KeUnstackDetachProcess(&ApcState);
		return STATUS_PROCESS_IS_PROTECTED;
	}

	//
	// Calculate the number of entries in the list.
	//

	ULONG NumberOfEntries = 0;

	for (auto* ListEntry = Peb->Ldr->InLoadOrderModuleList.Flink; ListEntry != &Peb->Ldr->InLoadOrderModuleList && ListEntry != nullptr; ListEntry = ListEntry->Flink)
	{
		NumberOfEntries++;
	}

	//
	// Allocate memory for the output.
	//

	RTL_PROCESS_MODULE_INFORMATION* ModuleEntries = NumberOfEntries != 0
		? (RTL_PROCESS_MODULE_INFORMATION*) CkAllocatePool(NonPagedPoolNx, NumberOfEntries * sizeof(RTL_PROCESS_MODULE_INFORMATION))
		: nullptr;

	if (ModuleEntries == nullptr)
	{
		//
		// We attached to the target process above; returning without
		// detaching here would leave this kernel thread stuck in the
		// target's address space and poison every later attach it makes.
		//

		KeUnstackDetachProcess(&ApcState);
		return NumberOfEntries != 0 ? STATUS_INSUFFICIENT_RESOURCES : STATUS_NO_MORE_ENTRIES;
	}

	//
	// Copy the entries to the buffer.
	//

	ULONG CurrentEntryIdx = 0;

	for (auto* ModuleEntry = (PLDR_DATA_TABLE_ENTRY) Peb->Ldr->InLoadOrderModuleList.Flink; ModuleEntry != (PLDR_DATA_TABLE_ENTRY) &Peb->Ldr->InLoadOrderModuleList && ModuleEntry != nullptr && CurrentEntryIdx < NumberOfEntries; ModuleEntry = (PLDR_DATA_TABLE_ENTRY) ModuleEntry->InLoadOrderLinks.Flink)
	{
		// 
		// Copy the most important fields.
		// 
		
		auto* SavedEntry = &ModuleEntries[CurrentEntryIdx];
		SavedEntry->ImageBase = ModuleEntry->DllBase;
		SavedEntry->MappedBase = ModuleEntry->DllBase;
		SavedEntry->ImageSize = ModuleEntry->SizeOfImage;
		SavedEntry->LoadCount = ModuleEntry->ObsoleteLoadCount;
		SavedEntry->Section = nullptr;
		SavedEntry->Flags = ModuleEntry->Flags;
		SavedEntry->InitOrderIndex = CurrentEntryIdx != 0 ? CurrentEntryIdx - 1 : 0;
		SavedEntry->LoadOrderIndex = CurrentEntryIdx != 0 ? CurrentEntryIdx - 1 : 0;
		SavedEntry->OffsetToFileName = 0;

		// 
		// Convert the UNICODE file path to ANSI.
		// 
					
		ANSI_STRING AnsiPath = { };
		AnsiPath.Buffer = (CHAR*) &SavedEntry->FullPathName[0];
		AnsiPath.Length = 0;
		AnsiPath.MaximumLength = sizeof(SavedEntry->FullPathName);

		if (NT_SUCCESS(RtlUnicodeStringToAnsiString(&AnsiPath, &ModuleEntry->FullDllName, FALSE)))
		{
			//
			// Calculate the offset to the filename. BaseDllName lives in
			// user-writable loader data and may be longer than the converted
			// path; the unchecked subtraction then wrapped the USHORT and
			// sent PsGetProcessModuleInformation reading far past FullPathName.
			//

			CONST USHORT BaseNameLength = (USHORT) (ModuleEntry->BaseDllName.Length / sizeof(WCHAR));

			if (BaseNameLength <= AnsiPath.Length)
				SavedEntry->OffsetToFileName = AnsiPath.Length - BaseNameLength;
		}

		++CurrentEntryIdx;
	}

	// 
	// Detach from the target process.
	// 

	KeUnstackDetachProcess(&ApcState);

	// 
	// Return the results.
	// 

	*OutModuleEntries = ModuleEntries;
	*OutNumberOfModules = min(NumberOfEntries, CurrentEntryIdx);
	return STATUS_SUCCESS;
}

/// <summary>
/// Gets information about a module with the given filename.
/// </summary>
/// <param name="InProcess">The process.</param>
/// <param name="InModuleFilename">The filename of the module.</param>
/// <param name="OutModuleInformation">The result.</param>
NTSTATUS PsGetProcessModuleInformation(CONST PEPROCESS InProcess, CONST CHAR* InModuleFilename, OUT OPTIONAL RTL_PROCESS_MODULE_INFORMATION* OutModuleInformation)
{
	NTSTATUS Status = { };

	// 
	// Verify the passed parameters.
	// 

	if (InProcess == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InModuleFilename == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	// 
	// Retrieve the modules loaded in the target process.
	// 

	RTL_PROCESS_MODULE_INFORMATION* Modules = nullptr;
	ULONG ModulesCount = 0;

	if (!NT_SUCCESS(Status = PsGetProcessModules(InProcess, &Modules, &ModulesCount)))
		return Status;

	// 
	// Search for a module at the given address.
	// 
	
	BOOLEAN HasFoundModule = FALSE;
	RTL_PROCESS_MODULE_INFORMATION* Module = nullptr;

	for (ULONG I = 0; I < ModulesCount; I++)
	{
		// 
		// Compare the current entry's name against the wanted module's name.
		// 
		
		if (RtlEqualString((CHAR*) &Modules[I].FullPathName[Modules[I].OffsetToFileName], InModuleFilename, TRUE))
		{
			HasFoundModule = TRUE;
			Module = &Modules[I];
			break;
		}
	}

	// 
	// If we've found the module, return the result.
	// 

	if (HasFoundModule && OutModuleInformation != nullptr)
		RtlCopyMemory(OutModuleInformation, Module, sizeof(RTL_PROCESS_MODULE_INFORMATION));
	
	// 
	// Release the memory allocated when retrieving the modules.
	// 

	CkFreePool(Modules);
	return HasFoundModule ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}

/// <summary>
/// Gets information about a module with the given filename.
/// </summary>
/// <param name="InProcess">The process.</param>
/// <param name="InModuleFilename">The filename of the module.</param>
/// <param name="OutModuleInformation">The result.</param>
NTSTATUS PsGetProcessModuleInformation(CONST PEPROCESS InProcess, CONST WCHAR* InModuleFilename, OUT OPTIONAL RTL_PROCESS_MODULE_INFORMATION* OutModuleInformation)
{
	NTSTATUS Status = { };

	// 
	// Verify the passed parameters.
	// 

	if (InProcess == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InModuleFilename == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	// 
	// Convert the UNICODE string to ANSI.
	// 
	
	UNICODE_STRING ModuleFilenameToConvert;
	RtlInitUnicodeString(&ModuleFilenameToConvert, InModuleFilename);

	ANSI_STRING ModuleFilename;

	if (NT_SUCCESS(Status = RtlUnicodeStringToAnsiString(&ModuleFilename, &ModuleFilenameToConvert, TRUE)))
	{
		Status = PsGetProcessModuleInformation(InProcess, ModuleFilename.Buffer, OutModuleInformation);
		RtlFreeAnsiString(&ModuleFilename);
	}

	return Status;
}

/// <summary>
/// Gets information about a module that matches the given address range.
/// </summary>
/// <param name="InProcess">The process.</param>
/// <param name="InModuleAddress">A virtual address pointing inside a module.</param>
/// <param name="OutModuleInformation">The result.</param>
NTSTATUS PsGetProcessModuleInformationByAddress(CONST PEPROCESS InProcess, CONST PVOID InModuleAddress, OUT OPTIONAL RTL_PROCESS_MODULE_INFORMATION* OutModuleInformation)
{
	NTSTATUS Status = { };

	// 
	// Verify the passed parameters.
	// 

	if (InProcess == nullptr)
		return STATUS_INVALID_PARAMETER_1;

	if (InModuleAddress == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	// 
	// Retrieve the modules loaded in the target process.
	// 

	RTL_PROCESS_MODULE_INFORMATION* Modules = nullptr;
	ULONG ModulesCount = 0;

	if (!NT_SUCCESS(Status = PsGetProcessModules(InProcess, &Modules, &ModulesCount)))
		return Status;

	// 
	// Search for a module at the given address.
	// 
	
	BOOLEAN HasFoundModule = FALSE;
	RTL_PROCESS_MODULE_INFORMATION* Module = nullptr;

	for (ULONG I = 0; I < ModulesCount; I++)
	{
		// 
		// Check if the given virtual address points inside this module's address range.
		// 

		if (InModuleAddress >= Modules[I].ImageBase &&
			InModuleAddress < RtlAddOffsetToPointer(Modules[I].ImageBase, Modules[I].ImageSize))
		{
			HasFoundModule = TRUE;
			Module = &Modules[I];
			break;
		}
	}

	// 
	// If we've found the module, return the result.
	// 

	if (HasFoundModule && OutModuleInformation != nullptr)
		RtlCopyMemory(OutModuleInformation, Module, sizeof(RTL_PROCESS_MODULE_INFORMATION));
	
	// 
	// Release the memory allocated when retrieving the modules.
	// 

	CkFreePool(Modules);
	return HasFoundModule ? STATUS_SUCCESS : STATUS_NOT_FOUND;
}

/// <summary>
/// Verifies and returns the DOS header of the module at the given address.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
PIMAGE_DOS_HEADER RtlModuleDosHeader(CONST PVOID InBaseAddress)
{
	// 
	// Verify the passed parameters.
	// 
	
	if (InBaseAddress == nullptr)
		return nullptr;

	// 
	// Verify if the DOS header is valid.
	// 
	
	auto* DosHeader = (PIMAGE_DOS_HEADER) InBaseAddress;

	if (DosHeader->e_magic != IMAGE_DOS_SIGNATURE)
		return nullptr;

	return DosHeader;
}

/// <summary>
/// Verifies and returns the NT headers of the module at the given address.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
PIMAGE_NT_HEADERS RtlModuleNtHeaders(CONST PVOID InBaseAddress)
{
	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return nullptr;

	// 
	// Retrieve the DOS header.
	// 

	auto* const DosHeader = RtlModuleDosHeader(InBaseAddress);

	if (DosHeader == nullptr)
		return nullptr;
	
	// 
	// Verify if the NT headers is valid.
	// 

	auto* NtHeaders = (PIMAGE_NT_HEADERS) RtlAddOffsetToPointer(InBaseAddress, DosHeader->e_lfanew);

	if (DosHeader->e_lfanew == 0 /* || NtHeaders->Signature != IMAGE_NT_SIGNATURE */ )
		return nullptr;

	return NtHeaders;
}

/// <summary>
/// Verifies and returns a pointer to the first section header of the module at the given address.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="OutNumberOfSections">The number of sections.</param>
PIMAGE_SECTION_HEADER RtlModuleSectionHeaders(CONST PVOID InBaseAddress, OPTIONAL OUT ULONG* OutNumberOfSections)
{
	// 
	// Verify the passed parameters.
	// 

	if (InBaseAddress == nullptr)
		return nullptr;

	// 
	// Retrieve the DOS header.
	// 

	auto* const DosHeader = RtlModuleDosHeader(InBaseAddress);

	if (DosHeader == nullptr)
		return nullptr;

	// 
	// Retrieve the NT headers.
	// 

	auto* const NtHeaders = RtlModuleNtHeaders(InBaseAddress);

	if (NtHeaders == nullptr)
		return nullptr;

	if (OutNumberOfSections != nullptr)
		*OutNumberOfSections = NtHeaders->FileHeader.NumberOfSections;

	//
	// The section table follows the optional header, whose size is given by
	// FileHeader.SizeOfOptionalHeader. Using the compile-time size of the
	// native IMAGE_NT_HEADERS was 16 bytes off for every PE32 image on x64
	// (e.g. 32-bit modules of WOW64 processes).
	//

	return (PIMAGE_SECTION_HEADER) RtlAddOffsetToPointer(&NtHeaders->OptionalHeader, NtHeaders->FileHeader.SizeOfOptionalHeader);
}

/// <summary>
/// Enumerates the sections headers of the module present at the given address.
/// </summary>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InCallback">The callback.</param>
NTSTATUS RtlEnumerateModuleSections(CONST PVOID InBaseAddress, ENUMERATE_MODULE_SECTIONS InCallback)
{
	return RtlEnumerateModuleSections<ENUMERATE_MODULE_SECTIONS>(InBaseAddress, InCallback, [] (ULONG InIndex, IMAGE_SECTION_HEADER* InSectionHeader, ENUMERATE_MODULE_SECTIONS InContext) -> bool
	{
		return InContext(InIndex, InSectionHeader);
	});
}

/// <summary>
/// Gets the address of a function exported by the specified module.
/// </summary>
/// <param name="InProcess">The process.</param>
/// <param name="InBaseAddress">The base address.</param>
/// <param name="InFunctionName">The name of the function.</param>
/// <param name="OutFunctionAddress">The address of the function.</param>
NTSTATUS RtlModuleFindExport(CONST PEPROCESS InProcess, CONST PVOID InBaseAddress, CONST CHAR* InFunctionName, OPTIONAL OUT PVOID* OutFunctionAddress)
{
	NTSTATUS Status = { };

	// 
	// Verify the passed parameters.
	// 
	
	if (InProcess == nullptr)
		return STATUS_INVALID_PARAMETER_1;
	
	if (InBaseAddress == nullptr)
		return STATUS_INVALID_PARAMETER_2;

	if (InFunctionName == nullptr)
		return STATUS_INVALID_PARAMETER_3;

	//
	// OutFunctionAddress is OPTIONAL (defaulted to nullptr in the header)
	// so callers can test for an export's existence; it used to be
	// rejected here, which made every such call fail.
	//

	// 
	// Attach to the process.
	// 

	KAPC_STATE ApcState = { };
	KeStackAttachProcess(InProcess, &ApcState);

	// 
	// Retrieve the NT headers.
	// 

	auto* const NtHeaders = RtlModuleNtHeaders(InBaseAddress);

	if (NtHeaders == nullptr)
	{
		KeUnstackDetachProcess(&ApcState);
		Status = STATUS_UNSUCCESSFUL;
		return Status;
	}

	// 
	// Check if the module is x64.
	// 

	if (NtHeaders->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
	{
		KeUnstackDetachProcess(&ApcState);
		Status = STATUS_NOT_SUPPORTED;
		return Status;
	}

	// 
	// Retrieve the exports directory.
	// 
	
	auto* const ExportsDirectoryDescriptor = &NtHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

	if (ExportsDirectoryDescriptor->VirtualAddress == NULL ||
		ExportsDirectoryDescriptor->Size == 0)
	{
		KeUnstackDetachProcess(&ApcState);
		Status = STATUS_NOT_SUPPORTED;
		return Status;
	}

	// 
	// Retrieve the arrays.
	// 

	auto* const ExportsDirectory = (IMAGE_EXPORT_DIRECTORY*) RtlAddOffsetToPointer(InBaseAddress, ExportsDirectoryDescriptor->VirtualAddress);
	auto* const ArrayOfFunctions = (ULONG*) RtlAddOffsetToPointer(InBaseAddress, ExportsDirectory->AddressOfFunctions);
	auto* const ArrayOfOrdinals	= (USHORT*) RtlAddOffsetToPointer(InBaseAddress, ExportsDirectory->AddressOfNameOrdinals);
	auto* const ArrayOfNames = (ULONG*) RtlAddOffsetToPointer(InBaseAddress, ExportsDirectory->AddressOfNames);

	// 
	// For each functions in the array...
	// 

	BOOLEAN HasFoundFunction = FALSE;
	PVOID FunctionAddress = nullptr;
	
	//
	// The old loop iterated 0..NumberOfFunctions for both search modes
	// and read ArrayOfOrdinals[I] / ArrayOfNames[I] in the loop header.
	// Those parallel arrays only have NumberOfNames entries, so a DLL
	// whose NumberOfFunctions > NumberOfNames (ordinal-only exports,
	// a common export pattern) got an out-of-bounds read inside the
	// mapped image on every iteration past NumberOfNames - even when
	// searching by ordinal, where neither value is used. Dispatch on
	// mode first, and only touch the parallel arrays in the name path.
	// Also bound Ordinal against NumberOfFunctions before using it to
	// index ArrayOfFunctions below.
	//

	auto  const SearchedOrdinal = (ULONG_PTR) InFunctionName;
	auto  const SearchingByOrdinal = SearchedOrdinal <= 0xFFFF;

	for (DWORD I = 0; I < ExportsDirectory->NumberOfFunctions; I++)
	{
		//
		// If we are searching for an ordinal...
		//

		if (SearchingByOrdinal)
		{
			if (SearchedOrdinal == (ULONG_PTR) ExportsDirectory->Base + I)
			{
				auto const OffsetToFunction = ArrayOfFunctions[I];

				//
				// An RVA of zero is an unused ordinal slot; returning it made
				// the module's base address look like the export.
				//

				if (OffsetToFunction == 0)
					break;

				//
				// An RVA inside the exports directory is a forwarder string,
				// not code. Forwarders are only resolved by name below, so
				// refuse instead of returning the string as a function.
				//

				if (OffsetToFunction >= ExportsDirectoryDescriptor->VirtualAddress &&
					OffsetToFunction <  ExportsDirectoryDescriptor->VirtualAddress + ExportsDirectoryDescriptor->Size)
				{
					Status = STATUS_NOT_SUPPORTED;
					break;
				}

				HasFoundFunction = TRUE;
				FunctionAddress = RtlAddOffsetToPointer(InBaseAddress, OffsetToFunction);
				break;
			}

			continue;
		}

		{
			//
			// We are searching by name...
			//

			if (I >= ExportsDirectory->NumberOfNames)
				break;

			auto  const Ordinal = ArrayOfOrdinals[I];
			auto  const OffsetToName = ArrayOfNames[I];
			auto* const Name = (CHAR*) RtlAddOffsetToPointer(InBaseAddress, OffsetToName);

			//
			// Check if the name matches.
			//

			if (!RtlEqualString(Name, InFunctionName))
				continue;

			//
			// Get the offset to the function. A malformed DLL could set
			// ArrayOfOrdinals[I] >= NumberOfFunctions; indexing
			// ArrayOfFunctions by that value would read past the exports
			// table into the image's other data and treat the garbage as
			// an RVA. Reject before dereferencing.
			//

			if ((ULONG) Ordinal >= ExportsDirectory->NumberOfFunctions)
				break;

			auto const OffsetToFunction = ArrayOfFunctions[Ordinal];

			if (OffsetToFunction <  ExportsDirectoryDescriptor->VirtualAddress ||
				OffsetToFunction >= ExportsDirectoryDescriptor->VirtualAddress + ExportsDirectoryDescriptor->Size)
			{
				HasFoundFunction = TRUE;
				FunctionAddress = RtlAddOffsetToPointer(InBaseAddress, OffsetToFunction);
				break;
			}

			//
			// The function offsets points inside the exports directory,
			// therefore it is a forwarded export/import and we need to parse it.
			//

			auto* const ForwardName = (CHAR*) RtlAddOffsetToPointer(InBaseAddress, OffsetToFunction);
			auto  const ForwardNameLength = RtlStringLength(ForwardName);
			auto* const SplitPoint = strchr(ForwardName, '.');

			//
			// A forwarder with no '.' in its name (a malformed or stripped
			// export) sent NULL through strchr; the old `SplitPoint + 1`
			// then handed address 0x1 to RtlStringLength and bugchecked.
			// Stop looking when the format is wrong instead.
			//

			if (SplitPoint == nullptr)
				break;

			auto* const FunctionName = SplitPoint + 1;
			auto  const ModuleNameLength = (SIZE_T) RtlSubOffsetFromPointer(SplitPoint, ForwardName);
			auto  const FunctionNameLength = RtlStringLength(FunctionName);

			//
			// Allocate memory for the module name and write to it.
			//

			auto* ModuleName = (CHAR*) CkAllocatePool(NonPagedPoolNx, ModuleNameLength + sizeof(".ext"));

			//
			// CkAllocatePool can return nullptr; dereferencing it in
			// RtlCopyMemory below would bugcheck the system under quota
			// or low-memory pressure.
			//

			if (ModuleName == nullptr)
				break;

			RtlCopyMemory(ModuleName, ForwardName, ModuleNameLength);

			// 
			// For each possible module extensions...
			// 

			CONST CHAR* PossibleExtensions[] = {
				".exe",
				".sys",
				".dll",
			};
			
			for (SIZE_T ExtensionIdx = 0; ExtensionIdx < ARRAYSIZE(PossibleExtensions); ExtensionIdx++)
			{
				// 
				// Write the extension to the end of the module name.
				// 

				RtlCopyMemory(RtlAddOffsetToPointer(ModuleName, ModuleNameLength), PossibleExtensions[ExtensionIdx], strlen(PossibleExtensions[ExtensionIdx]) + 1);

				// 
				// Attempt to find a module with this name in the process.
				// 

				RTL_PROCESS_MODULE_INFORMATION ModuleInformation = { };

				if (NT_SUCCESS(PsGetProcessModuleInformation(InProcess, ModuleName, &ModuleInformation)))
				{
					// 
					// Check if a function with that name exists in this module.
					// 

					PVOID ForwardedFunctionAddress = nullptr;
					
					if (NT_SUCCESS(RtlModuleFindExport(InProcess, ModuleInformation.ImageBase, FunctionName, &ForwardedFunctionAddress)))
					{
						HasFoundFunction = TRUE;
						FunctionAddress = ForwardedFunctionAddress;
						CkFreePool(ModuleName);
						ModuleName = nullptr;
						break;
					}
				}
			}

			// 
			// This was the function we were looking for, exit...
			// 

			if (ModuleName != nullptr)
				CkFreePool(ModuleName);
			break;
		}
	}

	// 
	// Detach from the process.
	// 

	KeUnstackDetachProcess(&ApcState);

	// 
	// Return the result.
	// 

	if (HasFoundFunction)
	{
		if (OutFunctionAddress != nullptr)
			*OutFunctionAddress = FunctionAddress;
		
		return STATUS_SUCCESS;
	}
	
    return NT_SUCCESS(Status) ? STATUS_NOT_FOUND : Status;
}
