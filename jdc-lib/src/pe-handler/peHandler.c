#include "peHandler.h"
#include "../file-handler/fileHandler.h"

enum JdcStatus isFilePE(const wchar_t* filePath, bool* isPERef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && isPERef)
	{
		IMAGE_DOS_HEADER dosHeader = { 0 };
		seek64(file, 0);
		fread(&dosHeader, 1, sizeof(dosHeader), file);
		fclose(file);

		*isPERef = dosHeader.e_magic == IMAGE_DOS_SIGNATURE;
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getArchitecturePE(const wchar_t* filePath, enum InstructionSetArchitecture* isaRef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && isaRef)
	{
		IMAGE_DOS_HEADER dosHeader = { 0 };
		seek64(file, 0);
		fread(&dosHeader, 1, sizeof(dosHeader), file);

		IMAGE_NT_HEADERS32 imageNtHeaders = { 0 };
		LONG imageNtHeadersAddress = dosHeader.e_lfanew;
		seek64(file, imageNtHeadersAddress);
		fread(&imageNtHeaders, 1, sizeof(imageNtHeaders), file);

		fclose(file);

		switch (imageNtHeaders.FileHeader.Machine)
		{
		case IMAGE_FILE_MACHINE_I386:
			*isaRef = X86_ISA;
			return SUCCESS_JDC;
		case IMAGE_FILE_MACHINE_AMD64:
			*isaRef = X86_64_ISA;
			return SUCCESS_JDC;
		}
	}

	return ERROR_JDC;
}

enum JdcStatus getImageNTHeadersInfo(FILE* file, bool is64Bit, struct IMAGE_NT_HEADERS_INFO* result)
{
	if (!result)
	{
		return ERROR_JDC;
	}

	IMAGE_DOS_HEADER dosHeader = { 0 };
	seek64(file, 0);
	fread(&dosHeader, 1, sizeof(dosHeader), file);

	if (is64Bit)
	{
		IMAGE_NT_HEADERS64 imageNtHeaders = { 0 };
		LONG imageNtHeadersAddress = dosHeader.e_lfanew;
		seek64(file, imageNtHeadersAddress);
		fread(&imageNtHeaders, 1, sizeof(imageNtHeaders), file);

		result->e_lfanew = dosHeader.e_lfanew;
		result->Signature = imageNtHeaders.Signature;
		result->FileHeader = imageNtHeaders.FileHeader;
		result->ImageBase = imageNtHeaders.OptionalHeader.ImageBase;
		result->AddressOfEntryPoint = imageNtHeaders.OptionalHeader.AddressOfEntryPoint;
		result->NumberOfRvaAndSizes = imageNtHeaders.OptionalHeader.NumberOfRvaAndSizes;
		memcpy(result->DataDirectory, imageNtHeaders.OptionalHeader.DataDirectory, sizeof(IMAGE_DATA_DIRECTORY) * IMAGE_NUMBEROF_DIRECTORY_ENTRIES);
	}
	else
	{
		IMAGE_NT_HEADERS32 imageNtHeaders = { 0 };
		LONG imageNtHeadersAddress = dosHeader.e_lfanew;
		seek64(file, imageNtHeadersAddress);
		fread(&imageNtHeaders, 1, sizeof(imageNtHeaders), file);

		result->e_lfanew = dosHeader.e_lfanew;
		result->Signature = imageNtHeaders.Signature;
		result->FileHeader = imageNtHeaders.FileHeader;
		result->ImageBase = imageNtHeaders.OptionalHeader.ImageBase;
		result->AddressOfEntryPoint = imageNtHeaders.OptionalHeader.AddressOfEntryPoint;
		result->NumberOfRvaAndSizes = imageNtHeaders.OptionalHeader.NumberOfRvaAndSizes;
		memcpy(result->DataDirectory, imageNtHeaders.OptionalHeader.DataDirectory, sizeof(IMAGE_DATA_DIRECTORY) * IMAGE_NUMBEROF_DIRECTORY_ENTRIES);
	}

	return SUCCESS_JDC;
}

enum JdcStatus getPEImageBase(const wchar_t* filePath, bool is64Bit, uint64_t* imageBaseRef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && imageBaseRef)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (!getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return 0;
		}

		fclose(file);
		*imageBaseRef = imageNtHeaders.ImageBase;
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getPEEntryPoint(const wchar_t* filePath, bool is64Bit, uint64_t* entryPointRef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && entryPointRef)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (!getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return 0;
		}

		fclose(file);
		*entryPointRef = imageNtHeaders.AddressOfEntryPoint;
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getNumOfPESections(const wchar_t* filePath, bool is64Bit, int32_t* numOfSectionsRef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && numOfSectionsRef)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (!getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return 0;
		}

		fclose(file);
		*numOfSectionsRef = imageNtHeaders.FileHeader.NumberOfSections;
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getAllPESectionHeaders(const wchar_t* filePath, bool is64Bit, struct FileSection* buffer, int32_t bufferLen)
{
	FILE* file = openFile(filePath, L"rb");
	if (file)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (ERROR_JDC == getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return ERROR_JDC;
		}

		if (bufferLen != imageNtHeaders.FileHeader.NumberOfSections)
		{
			fclose(file);
			return ERROR_JDC;
		}

		for (int32_t i = 0; i < imageNtHeaders.FileHeader.NumberOfSections; i++)
		{
			IMAGE_SECTION_HEADER sectionHeader = { 0 };
			LONG sectionAddress = (sizeof(IMAGE_SECTION_HEADER) * i) + imageNtHeaders.e_lfanew + sizeof(imageNtHeaders.Signature) + sizeof(imageNtHeaders.FileHeader) + imageNtHeaders.FileHeader.SizeOfOptionalHeader;
			seek64(file, sectionAddress);
			fread(&sectionHeader, 1, sizeof(sectionHeader), file);

			buffer[i].name = initializeJdcStrWithVal(sectionHeader.Name);

			if (sectionHeader.Characteristics & IMAGE_SCN_CNT_CODE)
			{
				buffer[i].type = CODE_FST;
			}
			else if (sectionHeader.Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA)
			{
				buffer[i].type = INIT_DATA_FST;
			}
			else if (sectionHeader.Characteristics & IMAGE_SCN_CNT_UNINITIALIZED_DATA)
			{
				buffer[i].type = UNINIT_DATA_FST;
			}
			else
			{
				buffer[i].type = OTHER_FST;
			}

			buffer[i].isReadOnly = !(sectionHeader.Characteristics & IMAGE_SCN_MEM_WRITE);
			buffer[i].rva = sectionHeader.VirtualAddress;
			buffer[i].fileOffset = sectionHeader.PointerToRawData;
			buffer[i].physicalSize = sectionHeader.SizeOfRawData;
		}

		fclose(file);
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getPESymbolByValue(const wchar_t* filePath, bool is64Bit, DWORD value, struct JdcStr* result)
{
	FILE* file = openFile(filePath, L"rb");
	if (file)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (ERROR_JDC == getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return ERROR_JDC;
		}

		for (DWORD i = 0; i < imageNtHeaders.FileHeader.NumberOfSymbols; i++)
		{
			IMAGE_SYMBOL symbol = { 0 };
			LONG symbolAddress = (sizeof(IMAGE_SYMBOL) * i) + imageNtHeaders.FileHeader.PointerToSymbolTable;
			seek64(file, symbolAddress);
			fread(&symbol, 1, sizeof(symbol), file);

			if (symbol.Value == value)
			{
				if (!symbol.N.Name.Short)
				{
					IMAGE_SYMBOL symbol = { 0 };
					LONG strTableAddress = imageNtHeaders.FileHeader.PointerToSymbolTable + imageNtHeaders.FileHeader.NumberOfSymbols;
					LONG nameAddress = strTableAddress + symbol.N.Name.Long;
					seek64(file, nameAddress);

					char tmpBuffer[50] = { 0 };
					fread(tmpBuffer, 1, 50, file);
					tmpBuffer[49] = 0;

					strcpyJdc(result, tmpBuffer);
				}
				else
				{
					strcpyJdc(result, symbol.N.ShortName);
				}

				fclose(file);
				return SUCCESS_JDC;
			}
		}

		fclose(file);
		return ERROR_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getNumOfPEImports(const wchar_t* filePath, bool is64Bit, int32_t* numOfImportsRef, int32_t* numOfLibrariesRef)
{
	FILE* file = openFile(filePath, L"rb");
	if (file && numOfImportsRef && numOfLibrariesRef)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (ERROR_JDC == getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return ERROR_JDC;
		}

		int32_t numOfImports = 0;
		int32_t numOfLibraries = 0;
		if (imageNtHeaders.NumberOfRvaAndSizes > 1)
		{
			DWORD importDirectoryTableAddress = imageNtHeaders.DataDirectory[1].VirtualAddress; // this is actually an RVA
			DWORD importDirectoryTableSize = imageNtHeaders.DataDirectory[1].Size;

			DWORD importDirectoryTableFileOffset = 0;
			if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, importDirectoryTableAddress, &importDirectoryTableFileOffset))
			{
				return ERROR_JDC;
			}

			for (DWORD i = 0; i < importDirectoryTableSize; i += sizeof(IMAGE_IMPORT_DESCRIPTOR))
			{
				IMAGE_IMPORT_DESCRIPTOR importDescriptor = { 0 };
				seek64(file, importDirectoryTableFileOffset + i);
				fread(&importDescriptor, 1, sizeof(importDescriptor), file);

				if (!importDescriptor.Characteristics)
				{
					break;
				}

				numOfLibraries++;

				DWORD importLookupTableFileOffset = 0;
				if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, importDescriptor.Characteristics, &importLookupTableFileOffset))
				{
					return ERROR_JDC;
				}

				int32_t j = 0;
				while (1)
				{
					DWORD lookupValue = 0;
					seek64(file, importLookupTableFileOffset + j);
					fread(&lookupValue, 1, sizeof(lookupValue), file);

					if (!lookupValue)
					{
						break;
					}

					if (!(lookupValue & 0x80000000)) // import by name
					{
						// checking for null name
						char firstChar = 0;
						DWORD nameFileOffset = 0;
						if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, lookupValue + 2, &nameFileOffset))
						{
							return ERROR_JDC;
						}

						seek64(file, nameFileOffset);
						fread(&firstChar, 1, sizeof(firstChar), file);

						if (firstChar == 0)
						{
							continue;
						}

						numOfImports++;
					}

					j += is64Bit ? 8 : 4;
				}
			}
		}

		fclose(file);
		*numOfImportsRef = numOfImports;
		*numOfLibrariesRef = numOfLibraries;
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

enum JdcStatus getAllPEImports(const wchar_t* filePath, bool is64Bit, struct ImportedFunction* importsBuffer, int32_t importsBufferLen, struct JdcStr* libraryNamesBuffer, int32_t libraryNamesBufferLen)
{
	FILE* file = openFile(filePath, L"rb");
	if (file)
	{
		struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
		if (ERROR_JDC == getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
		{
			fclose(file);
			return ERROR_JDC;
		}

		int32_t importsIndex = 0;
		if (imageNtHeaders.NumberOfRvaAndSizes > 1)
		{
			DWORD importDirectoryTableAddress = imageNtHeaders.DataDirectory[1].VirtualAddress; // this is actually an RVA
			DWORD importDirectoryTableSize = imageNtHeaders.DataDirectory[1].Size;

			DWORD importDirectoryTableFileOffset = 0;
			if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, importDirectoryTableAddress, &importDirectoryTableFileOffset))
			{
				return ERROR_JDC;
			}

			int32_t libraryIndex = 0;
			for (DWORD i = 0; i < importDirectoryTableSize; i += sizeof(IMAGE_IMPORT_DESCRIPTOR))
			{
				IMAGE_IMPORT_DESCRIPTOR importDescriptor = { 0 };
				seek64(file, importDirectoryTableFileOffset + i);
				fread(&importDescriptor, 1, sizeof(importDescriptor), file);

				if (!importDescriptor.Characteristics)
				{
					break;
				}

				if (libraryIndex < libraryNamesBufferLen)
				{
					char libraryName[255] = { 0 };
					DWORD libraryNameFileOffset = 0;
					if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, importDescriptor.Name, &libraryNameFileOffset))
					{
						return ERROR_JDC;
					}

					seek64(file, libraryNameFileOffset);
					fread(libraryName, 1, 255, file);
					libraryNamesBuffer[libraryIndex] = initializeJdcStrWithVal(libraryName);
				}

				DWORD importLookupTableFileOffset = 0;
				if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, importDescriptor.Characteristics, &importLookupTableFileOffset))
				{
					return ERROR_JDC;
				}

				int32_t j = 0;
				while (importsIndex < importsBufferLen)
				{
					DWORD lookupValue = 0;
					seek64(file, importLookupTableFileOffset + j);
					fread(&lookupValue, 1, sizeof(lookupValue), file);

					if (!lookupValue)
					{
						break;
					}

					if (!(lookupValue & 0x80000000)) // import by name. import by ordinal needs to be implemented
					{
						char symbolName[255] = { 0 };
						DWORD nameFileOffset = 0;
						if (ERROR_JDC == rvaToFileOffsetPE(file, is64Bit, lookupValue + 2, &nameFileOffset))
						{
							return ERROR_JDC;
						}

						seek64(file, nameFileOffset);
						fread(symbolName, 1, 255, file);

						if (symbolName[0] == 0)
						{
							continue;
						}

						importsBuffer[importsIndex].function.name = initializeJdcStrWithSize(255);
						if (!demangleCppSymbol(symbolName, importsBuffer[importsIndex].function.name.buffer, 255))
						{
							strcpyJdc(&importsBuffer[importsIndex].function.name, symbolName);
						}

						importsBuffer[importsIndex].address = imageNtHeaders.ImageBase + importDescriptor.FirstThunk + j;
						importsBuffer[importsIndex].libraryNameIndex = libraryIndex;

						importsIndex++;
					}

					j += is64Bit ? 8 : 4;
				}

				libraryIndex++;
			}
		}

		fclose(file);
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

static enum JdcStatus rvaToFileOffsetPE(FILE* file, bool is64Bit, DWORD rva, DWORD* fileOffsetRef)
{
	struct IMAGE_NT_HEADERS_INFO imageNtHeaders = { 0 };
	if (ERROR_JDC == getImageNTHeadersInfo(file, is64Bit, &imageNtHeaders))
	{
		return ERROR_JDC;
	}

	DWORD fileOffset = 0;
	for (int32_t i = 0; i < imageNtHeaders.FileHeader.NumberOfSections; i++)
	{
		IMAGE_SECTION_HEADER sectionHeader = { 0 };
		LONG sectionAddress = (sizeof(IMAGE_SECTION_HEADER) * i) + imageNtHeaders.e_lfanew + sizeof(imageNtHeaders.Signature) + sizeof(imageNtHeaders.FileHeader) + imageNtHeaders.FileHeader.SizeOfOptionalHeader;
		seek64(file, sectionAddress);
		fread(&sectionHeader, 1, sizeof(sectionHeader), file);

		if (rva >= sectionHeader.VirtualAddress && rva < sectionHeader.VirtualAddress + sectionHeader.SizeOfRawData)
		{
			fileOffset = (rva - sectionHeader.VirtualAddress) + sectionHeader.PointerToRawData;
			break;
		}
	}

	*fileOffsetRef = fileOffset;
	return SUCCESS_JDC;
}

enum JdcStatus generatePEHeadersInfoStr(const wchar_t* filePath, struct JdcStr* result)
{
	FILE* file = openFile(filePath, L"rb");
	if (file)
	{
		IMAGE_DOS_HEADER dosHeader = { 0 };
		seek64(file, 0);
		fread(&dosHeader, 1, sizeof(dosHeader), file);

		generateDOSHeaderInfoStr(&dosHeader, result);

		IMAGE_NT_HEADERS64 imageNtHeaders = { 0 };
		LONG imageNtHeadersAddress = dosHeader.e_lfanew;
		seek64(file, imageNtHeadersAddress);
		fread(&imageNtHeaders, 1, sizeof(imageNtHeaders), file);

		generateFileHeaderInfoStr(&imageNtHeaders.FileHeader, result);
		generateOptionalHeaderInfoStr(&imageNtHeaders.OptionalHeader, result);

		fclose(file);
		return SUCCESS_JDC;
	}

	return ERROR_JDC;
}

static void generateDOSHeaderInfoStr(IMAGE_DOS_HEADER* dosHeader, struct JdcStr* result)
{
	strcatJdc(result, "IMAGE_DOS_HEADER\n\n");
	sprintfJdc(result, true, "0x0\te_magic\t0x%llX\tMagic number\n", dosHeader->e_magic);
	sprintfJdc(result, true, "0x2\te_cblp\t%d\tBytes on last page of file\n", dosHeader->e_cblp);
	sprintfJdc(result, true, "0x4\te_cp\t%d\tPages in file\n", dosHeader->e_cp);
	sprintfJdc(result, true, "0x6\te_crlc\t%d\tRelocations\n", dosHeader->e_crlc);
	sprintfJdc(result, true, "0x8\te_cparhdr\t0x%llX\tSize of header in paragraphs\n", dosHeader->e_cparhdr);
	sprintfJdc(result, true, "0xA\te_minalloc\t0x%llX\tMinimum extra paragraphs needed\n", dosHeader->e_minalloc);
	sprintfJdc(result, true, "0xC\te_maxalloc\t0x%llX\tMaximum extra paragraphs needed\n", dosHeader->e_maxalloc);
	sprintfJdc(result, true, "0xE\te_ss\t0x%llX\tInitial (relative) SS value\n", dosHeader->e_ss);
	sprintfJdc(result, true, "0x10\te_sp\t0x%llX\tInitial SP value\n", dosHeader->e_sp);
	sprintfJdc(result, true, "0x12\te_csum\t0x%llX\tChecksum\n", dosHeader->e_csum);
	sprintfJdc(result, true, "0x14\te_ip\t0x%llX\tInitial IP value\n", dosHeader->e_ip);
	sprintfJdc(result, true, "0x16\te_cs\t0x%llX\tInitial (relative) CS value\n", dosHeader->e_cs);
	sprintfJdc(result, true, "0x18\te_lfarlc\t0x%llX\tFile address of relocation table\n", dosHeader->e_lfarlc);
	sprintfJdc(result, true, "0x1A\te_ovno\t0x%llX\tOverlay number\n", dosHeader->e_ovno);
	sprintfJdc(result, true, "0x1C\te_res[4]\t");
	for (int32_t i = 0; i < 4; i++)
	{
		sprintfJdc(result, true, "0x%llX", dosHeader->e_res[i]);
		if (i != 3)
		{
			strcatJdc(result, ", ");
		}
		else
		{
			strcatJdc(result, "\tReserved words\n");
		}
	}

	sprintfJdc(result, true, "0x24\te_oemid\t0x%llX\tOEM identifier (for e_oeminfo)\n", dosHeader->e_oemid);
	sprintfJdc(result, true, "0x26\te_oeminfo\t0x%llX\tOEM information; e_oemid specific\n", dosHeader->e_oeminfo);

	sprintfJdc(result, true, "0x28\te_res2[10]\t");
	for (int32_t i = 0; i < 10; i++)
	{
		sprintfJdc(result, true, "0x%llX", dosHeader->e_res2[i]);
		if (i != 9)
		{
			strcatJdc(result, ", ");
		}
		else
		{
			strcatJdc(result, "\tReserved words\n");
		}
	}

	sprintfJdc(result, true, "0x3C\te_lfanew\t0x%llX\tFile address of new exe header\n", dosHeader->e_lfanew);
}

static void generateFileHeaderInfoStr(IMAGE_FILE_HEADER* fileHeader, struct JdcStr* result)
{
	strcatJdc(result, "IMAGE_FILE_HEADER\n\n");

	strcatJdc(result, "0x0\tMachine\t");
	switch (fileHeader->Machine)
	{
	case IMAGE_FILE_MACHINE_UNKNOWN:
		strcatJdc(result, "IMAGE_FILE_MACHINE_UNKNOWN (0x0)\tThe content of this field is assumed to be applicable to any machine type\n");
		break;
	case IMAGE_FILE_MACHINE_ALPHA:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ALPHA (0x184)\tAlpha AXP, 32-bit address space\n");
		break;
	case IMAGE_FILE_MACHINE_ALPHA64: // same as IMAGE_FILE_MACHINE_AXP64
		strcatJdc(result, "IMAGE_FILE_MACHINE_ALPHA64, IMAGE_FILE_MACHINE_AXP64 (0x284)\tAlpha 64, 64-bit address space\n");
		break;
	case IMAGE_FILE_MACHINE_AM33:
		strcatJdc(result, "IMAGE_FILE_MACHINE_AM33 (0x1D3)\tMatsushita AM33\n");
		break;
	case IMAGE_FILE_MACHINE_AMD64:
		strcatJdc(result, "IMAGE_FILE_MACHINE_AMD64 (0x8664)\tx64\n");
		break;
	case IMAGE_FILE_MACHINE_ARM:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ARM (0x1C0)\tARM little endian\n");
		break;
	case IMAGE_FILE_MACHINE_ARM64:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ARM64 (0xAA64)\tARM64 little endian\n");
		break;
	case 0xA641:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ARM64EC (0xA641)\tABI that enables interoperability between native ARM64 and emulated x64 code.\n");
		break;
	case 0xA64E:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ARM64X (0xA64E)\tBinary format that allows both native ARM64 and ARM64EC code to coexist in the same file.\n");
		break;
	case IMAGE_FILE_MACHINE_ARMNT:
		strcatJdc(result, "IMAGE_FILE_MACHINE_ARMNT (0x1C4)\tARM Thumb-2 little endian\n");
		break;
	case IMAGE_FILE_MACHINE_EBC:
		strcatJdc(result, "IMAGE_FILE_MACHINE_EBC (0xEBC)\tEFI byte code\n");
		break;
	case IMAGE_FILE_MACHINE_I386:
		strcatJdc(result, "IMAGE_FILE_MACHINE_I386 (0x14C)\tIntel 386 or later processors and compatible processors\n");
		break;
	case IMAGE_FILE_MACHINE_IA64:
		strcatJdc(result, "IMAGE_FILE_MACHINE_IA64 (0x200)\tIntel Itanium processor family\n");
		break;
	case 0x6232:
		strcatJdc(result, "IMAGE_FILE_MACHINE_LOONGARCH32 (0x6232)\tLoongArch 32-bit processor family\n");
		break;
	case 0x6264:
		strcatJdc(result, "IMAGE_FILE_MACHINE_LOONGARCH64 (0x6264)\tLoongArch 64-bit processor family\n");
		break;
	case IMAGE_FILE_MACHINE_M32R:
		strcatJdc(result, "IMAGE_FILE_MACHINE_M32R (0x9041)\tMitsubishi M32R little endian\n");
		break;
	case IMAGE_FILE_MACHINE_MIPS16:
		strcatJdc(result, "IMAGE_FILE_MACHINE_MIPS16 (0x266)\tMIPS16\n");
		break;
	case IMAGE_FILE_MACHINE_MIPSFPU:
		strcatJdc(result, "IMAGE_FILE_MACHINE_MIPSFPU (0x366)\tMIPS with FPU\n");
		break;
	case IMAGE_FILE_MACHINE_MIPSFPU16:
		strcatJdc(result, "IMAGE_FILE_MACHINE_MIPSFPU16 (0x466)\tMIPS16 with FPU\n");
		break;
	case IMAGE_FILE_MACHINE_POWERPC:
		strcatJdc(result, "IMAGE_FILE_MACHINE_POWERPC (0x1F0)\tPower PC little endian\n");
		break;
	case IMAGE_FILE_MACHINE_POWERPCFP:
		strcatJdc(result, "IMAGE_FILE_MACHINE_POWERPCFP (0x1F1)\tPower PC with floating point support\n");
		break;
	case 0x160:
		strcatJdc(result, "IMAGE_FILE_MACHINE_R3000BE (0x160)\tMIPS I compatible 32-bit big endian\n");
		break;
	case IMAGE_FILE_MACHINE_R3000:
		strcatJdc(result, "IMAGE_FILE_MACHINE_R3000 (0x162)\tMIPS I compatible 32-bit little endian\n");
		break;
	case IMAGE_FILE_MACHINE_R4000:
		strcatJdc(result, "IMAGE_FILE_MACHINE_R4000 (0x166)\tMIPS III compatible 64-bit little endian\n");
		break;
	case IMAGE_FILE_MACHINE_R10000:
		strcatJdc(result, "IMAGE_FILE_MACHINE_R10000 (0x168)\tMIPS IV compatible 64-bit little endian\n");
		break;
	case 0x5032:
		strcatJdc(result, "IMAGE_FILE_MACHINE_RISCV32 (0x5032)\tRISC-V 32-bit address space\n");
		break;
	case 0x5064:
		strcatJdc(result, "IMAGE_FILE_MACHINE_RISCV64 (0x5064)\tRISC-V 64-bit address space\n");
		break;
	case 0x5128:
		strcatJdc(result, "IMAGE_FILE_MACHINE_RISCV128 (0x5128)\tRISC-V 128-bit address space\n");
		break;
	case IMAGE_FILE_MACHINE_SH3:
		strcatJdc(result, "IMAGE_FILE_MACHINE_SH3 (0x1A2)\tHitachi SH3\n");
		break;
	case IMAGE_FILE_MACHINE_SH3DSP:
		strcatJdc(result, "IMAGE_FILE_MACHINE_SH3DSP (0x1A3)\tHitachi SH3 DSP\n");
		break;
	case IMAGE_FILE_MACHINE_SH4:
		strcatJdc(result, "IMAGE_FILE_MACHINE_SH4 (0x1A6)\tHitachi SH4\n");
		break;
	case IMAGE_FILE_MACHINE_SH5:
		strcatJdc(result, "IMAGE_FILE_MACHINE_SH5 (0x1A8)\tHitachi SH5\n");
		break;
	case IMAGE_FILE_MACHINE_THUMB:
		strcatJdc(result, "IMAGE_FILE_MACHINE_THUMB (0x1C2)\tThumb\n");
		break;
	case IMAGE_FILE_MACHINE_WCEMIPSV2:
		strcatJdc(result, "IMAGE_FILE_MACHINE_WCEMIPSV2 (0x169)\tMIPS little-endian WCE v2\n");
		break;
	}

	sprintfJdc(result, true, "0x2\tNumberOfSections\t%d\tNumber of sections\n", fileHeader->NumberOfSections);
	sprintfJdc(result, true, "0x4\tTimeDateStamp\t%d\tThe low 32 bits of the number of seconds since 00:00 January 1, 1970 (a C run-time time_t value), which indicates when the file was created.\n", fileHeader->TimeDateStamp);
	sprintfJdc(result, true, "0x8\tPointerToSymbolTable\t0x%llX\tFile offset of the COFF symbol table\n", fileHeader->PointerToSymbolTable);
	sprintfJdc(result, true, "0xC\tNumberOfSymbols\t%d\tNumber of entries in the symbol table\n", fileHeader->NumberOfSymbols);
	sprintfJdc(result, true, "0x10\tSizeOfOptionalHeader\t0x%llX\tSize of the optional header\n", fileHeader->SizeOfOptionalHeader);

	sprintfJdc(result, true, "0x12\tCharacteristics\t0x%llX", fileHeader->Characteristics);
	bool gotFirstFlag = false;
	if (fileHeader->Characteristics & IMAGE_FILE_RELOCS_STRIPPED)
	{
		strcatJdc(result, " (IMAGE_FILE_RELOCS_STRIPPED");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_EXECUTABLE_IMAGE)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_EXECUTABLE_IMAGE", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_LINE_NUMS_STRIPPED)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_LINE_NUMS_STRIPPED", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_LOCAL_SYMS_STRIPPED)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_LOCAL_SYMS_STRIPPED", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & 0x0010)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_AGGRESSIVE_WS_TRIM", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_LARGE_ADDRESS_AWARE)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_LARGE_ADDRESS_AWARE", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_BYTES_REVERSED_LO)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_BYTES_REVERSED_LO", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_32BIT_MACHINE)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_32BIT_MACHINE", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_DEBUG_STRIPPED)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_DEBUG_STRIPPED", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_REMOVABLE_RUN_FROM_SWAP)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_REMOVABLE_RUN_FROM_SWAP", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_NET_RUN_FROM_SWAP)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_NET_RUN_FROM_SWAP", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_SYSTEM)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_SYSTEM", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_DLL)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_DLL", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_UP_SYSTEM_ONLY)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_UP_SYSTEM_ONLY", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (fileHeader->Characteristics & IMAGE_FILE_BYTES_REVERSED_HI)
	{
		sprintfJdc(result, true, "%sIMAGE_FILE_BYTES_REVERSED_HI", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}

	if (gotFirstFlag)
	{
		strcatJdc(result, ")");
	}
	strcatJdc(result, "\tFlags that indicate the attributes of the file\n");
}

static void generateOptionalHeaderInfoStr(IMAGE_OPTIONAL_HEADER64* optionalHeader, struct JdcStr* result)
{
	strcatJdc(result, "IMAGE_OPTIONAL_HEADER\n\n");

	sprintfJdc(result, true, "0x0\tMagic\t0x%llX\t", optionalHeader->Magic);
	switch (optionalHeader->Magic)
	{
	case 0x10B:
		strcatJdc(result, "PE32\n");
		break;
	case 0x107:
		strcatJdc(result, "ROM image\n");
		break;
	case 0x20B:
		strcatJdc(result, "PE32+\n");
		break;
	}

	sprintfJdc(result, true, "0x2\tMajorLinkerVersion\t0x%llX\tLinker major version number\n", optionalHeader->MajorLinkerVersion);
	sprintfJdc(result, true, "0x3\tMinorLinkerVersion\t0x%llX\tLinker minor version number\n", optionalHeader->MinorLinkerVersion);
	sprintfJdc(result, true, "0x4\tSizeOfCode\t0x%llX\tSize of all code sections\n", optionalHeader->SizeOfCode);
	sprintfJdc(result, true, "0x8\tSizeOfInitializedData\t0x%llX\tSize of all initialized data sections\n", optionalHeader->SizeOfInitializedData);
	sprintfJdc(result, true, "0xC\tSizeOfUninitializedData\t0x%llX\tSize of all uninitialized data sections\n", optionalHeader->SizeOfUninitializedData);
	sprintfJdc(result, true, "0x10\tAddressOfEntryPoint\t0x%llX\tAddress of the entry point relative to the image base when the executable file is loaded into memory\n", optionalHeader->AddressOfEntryPoint);
	sprintfJdc(result, true, "0x14\tBaseOfCode\t0x%llX\tAddress that is relative to the image base of the beginning-of-code section when it is loaded into memory\n", optionalHeader->BaseOfCode);

	// after this point there are differenences between 32 and 64 bit versions
	bool x64 = optionalHeader->Magic == 0x20b;
	if (x64)
	{
		sprintfJdc(result, true, "0x18\tImageBase\t0x%llX\tPreferred address of the first byte of image when loaded into memory\n", optionalHeader->ImageBase);
	}
	else
	{
		sprintfJdc(result, true, "0x18\tBaseOfData\t0x%llX\tAddress that is relative to the image base of the beginning-of-data section when it is loaded into memory\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->BaseOfData);
		sprintfJdc(result, true, "0x1C\tImageBase\t0x%llX\tPreferred address of the first byte of image when loaded into memory\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->ImageBase);
	}

	// the offsets for the 32 and 64 bit versions are the same for the next few fields
	sprintfJdc(result, true, "0x20\tSectionAlignment\t0x%llX\tAlignment (in bytes) of sections when they are loaded into memory\n", optionalHeader->SectionAlignment);
	sprintfJdc(result, true, "0x24\tFileAlignment\t0x%llX\tAlignment factor (in bytes) that is used to align the raw data of sections in the image file\n", optionalHeader->FileAlignment);
	sprintfJdc(result, true, "0x28\tMajorOperatingSystemVersion\t0x%llX\tMajor version number of the required operating system\n", optionalHeader->MajorOperatingSystemVersion);
	sprintfJdc(result, true, "0x2A\tMinorOperatingSystemVersion\t0x%llX\tMinor version number of the required operating system\n", optionalHeader->MinorOperatingSystemVersion);
	sprintfJdc(result, true, "0x2C\tMajorImageVersion\t0x%llX\tMajor version number of the image\n", optionalHeader->MajorImageVersion);
	sprintfJdc(result, true, "0x2E\tMinorImageVersion\t0x%llX\tMinor version number of the image\n", optionalHeader->MinorImageVersion);
	sprintfJdc(result, true, "0x30\tMajorSubsystemVersion\t0x%llX\tMajor version number of the subsystem\n", optionalHeader->MajorSubsystemVersion);
	sprintfJdc(result, true, "0x32\tMinorSubsystemVersion\t0x%llX\tMinor version number of the subsystem\n", optionalHeader->MinorSubsystemVersion);
	sprintfJdc(result, true, "0x34\tWin32VersionValue\t0x%llX\tReserved, must be zero\n", optionalHeader->Win32VersionValue);
	sprintfJdc(result, true, "0x38\tSizeOfImage\t0x%llX\tSize (in bytes) of the image, including all headers\n", optionalHeader->SizeOfImage);
	sprintfJdc(result, true, "0x3C\tSizeOfHeaders\t0x%llX\tCombined size of an MS-DOS stub, PE header, and section headers rounded up to a multiple of FileAlignment\n", optionalHeader->SizeOfHeaders);
	sprintfJdc(result, true, "0x40\tCheckSum\t0x%llX\tImage file checksum\n", optionalHeader->CheckSum);

	strcatJdc(result, "0x44\tSubsystem\t");
	switch (optionalHeader->Subsystem)
	{
	case IMAGE_SUBSYSTEM_UNKNOWN:
		strcatJdc(result, "IMAGE_SUBSYSTEM_UNKNOWN (0)\tAn unknown subsystem\n");
		break;
	case IMAGE_SUBSYSTEM_NATIVE:
		strcatJdc(result, "IMAGE_SUBSYSTEM_NATIVE (1)\tDevice drivers and native Windows processes\n");
		break;
	case IMAGE_SUBSYSTEM_WINDOWS_GUI:
		strcatJdc(result, "IMAGE_SUBSYSTEM_WINDOWS_GUI (2)\tThe Windows graphical user interface (GUI) subsystem\n");
		break;
	case IMAGE_SUBSYSTEM_WINDOWS_CUI:
		strcatJdc(result, "IMAGE_SUBSYSTEM_WINDOWS_CUI (3)\tThe Windows character subsystem\n");
		break;
	case IMAGE_SUBSYSTEM_OS2_CUI:
		strcatJdc(result, "IMAGE_SUBSYSTEM_OS2_CUI (5)\tThe OS/2 character subsystem\n");
		break;
	case IMAGE_SUBSYSTEM_POSIX_CUI:
		strcatJdc(result, "IMAGE_SUBSYSTEM_POSIX_CUI (7)\tThe Posix character subsystem\n");
		break;
	case IMAGE_SUBSYSTEM_NATIVE_WINDOWS:
		strcatJdc(result, "IMAGE_SUBSYSTEM_NATIVE_WINDOWS (8)\tNative Win9x driver\n");
		break;
	case IMAGE_SUBSYSTEM_WINDOWS_CE_GUI:
		strcatJdc(result, "IMAGE_SUBSYSTEM_WINDOWS_CE_GUI (9)\tWindows CE\n");
		break;
	case IMAGE_SUBSYSTEM_EFI_APPLICATION:
		strcatJdc(result, "IMAGE_SUBSYSTEM_EFI_APPLICATION (10)\tAn Extensible Firmware Interface (EFI) application\n");
		break;
	case IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER:
		strcatJdc(result, "IMAGE_SUBSYSTEM_EFI_BOOT_SERVICE_DRIVER (11)\tAn EFI driver with boot services\n");
		break;
	case IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER:
		strcatJdc(result, "IMAGE_SUBSYSTEM_EFI_RUNTIME_DRIVER (12)\tAn EFI driver with run-time services\n");
		break;
	case IMAGE_SUBSYSTEM_EFI_ROM:
		strcatJdc(result, "IMAGE_SUBSYSTEM_EFI_ROM (13)\tAn EFI ROM image\n");
		break;
	case IMAGE_SUBSYSTEM_XBOX:
		strcatJdc(result, "IMAGE_SUBSYSTEM_XBOX (14)\tXBOX\n");
		break;
	case IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION:
		strcatJdc(result, "IMAGE_SUBSYSTEM_WINDOWS_BOOT_APPLICATION (16)\tWindows boot application\n");
		break;
	}

	sprintfJdc(result, true, "0x46\tDllCharacteristics\t0x%llX", optionalHeader->DllCharacteristics);
	bool gotFirstFlag = false;
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA)
	{
		strcatJdc(result, " (IMAGE_DLLCHARACTERISTICS_HIGH_ENTROPY_VA ");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_NX_COMPAT)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_NX_COMPAT", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_NO_ISOLATION)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_NO_ISOLATION", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_NO_SEH)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_NO_SEH", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_NO_BIND)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_NO_BIND", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_APPCONTAINER)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_APPCONTAINER", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_WDM_DRIVER)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_WDM_DRIVER", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_GUARD_CF)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_GUARD_CF ", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}
	if (optionalHeader->DllCharacteristics & IMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE)
	{
		sprintfJdc(result, true, "%sIMAGE_DLLCHARACTERISTICS_TERMINAL_SERVER_AWARE ", gotFirstFlag ? " | " : " (");
		gotFirstFlag = true;
	}

	if (gotFirstFlag)
	{
		strcatJdc(result, ")");
	}
	strcatJdc(result, "\tDLL characteristics of the image\n");

	sprintfJdc(result, true, "0x48\tSizeOfStackReserve\t0x%llX\tSize of the stack to reserve\n", optionalHeader->SizeOfStackReserve);

	if (x64)
	{
		sprintfJdc(result, true, "0x50\tSizeOfStackCommit\t0x%llX\tSize of the stack to commit\n", optionalHeader->SizeOfStackCommit);
		sprintfJdc(result, true, "0x58\tSizeOfHeapReserve\t0x%llX\tSize of the local heap space to reserve\n", optionalHeader->SizeOfHeapReserve);;
		sprintfJdc(result, true, "0x60\tSizeOfHeapCommit\t0x%llX\tSize of the local heap space to commit\n", optionalHeader->SizeOfHeapCommit);
		sprintfJdc(result, true, "0x68\tLoaderFlags\t0x%llX\tReserved, must be zero\n", optionalHeader->LoaderFlags);
		sprintfJdc(result, true, "0x6C\tNumberOfRvaAndSizes\t0x%llX\tNumber of data-directory entries in the remainder of the optional header\n", optionalHeader->NumberOfRvaAndSizes);
	}
	else
	{
		sprintfJdc(result, true, "0x4C\tSizeOfStackCommit\t0x%llX\tSize of the stack to commit\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->SizeOfStackCommit);
		sprintfJdc(result, true, "0x50\tSizeOfHeapReserve\t0x%llX\tSize of the local heap space to reserve\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->SizeOfHeapReserve);;
		sprintfJdc(result, true, "0x54\tSizeOfHeapCommit\t0x%llX\tSize of the local heap space to commit\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->SizeOfHeapCommit);
		sprintfJdc(result, true, "0x58\tLoaderFlags\t0x%llX\tReserved, must be zero\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->LoaderFlags);
		sprintfJdc(result, true, "0x5C\tNumberOfRvaAndSizes\t0x%llX\tNumber of data-directory entries in the remainder of the optional header\n", ((IMAGE_OPTIONAL_HEADER32*)optionalHeader)->NumberOfRvaAndSizes);
	}
}