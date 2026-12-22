#include "disassemblyTextCtrl.h"
#include "mainGui.h"

#include "disassembler/disassembler.h"
#include "decompiler/functions.h"
#include "decompiler/decompilationUtils.h"

DisassemblyTextCtrl::DisassemblyTextCtrl(wxWindow* parent, MainGui* mainGuiRef, wxString name, enum InstructionSetArchitecture architecture, uint8_t* instructionBytes, struct DisassembledInstruction* disassembledInstructions, int32_t amountOfInstructions) : JdcTextCtrl(parent, mainGuiRef, name)
{
	Bind(wxEVT_CONTEXT_MENU, &DisassemblyTextCtrl::DisassemblyRightClickOptions, this);
	Bind(wxEVT_CHAR_HOOK, &DisassemblyTextCtrl::OnDisassemblyKeyDown, this);
	Bind(wxEVT_STC_UPDATEUI, &DisassemblyTextCtrl::OnUpdateDisassemblyUI, this);

	Initialize(architecture, instructionBytes, disassembledInstructions, amountOfInstructions, -1, 0);
}

void DisassemblyTextCtrl::ClearData()
{
	instructions = 0;
	numOfInstructions = 0;

	ClearText();
}

void DisassemblyTextCtrl::Initialize(enum InstructionSetArchitecture architecture, uint8_t* instructionBytes, struct DisassembledInstruction* disassembledInstructions, int32_t amountOfInstructions, int32_t centerInstructionIndex, uint64_t errorAddress)
{
	if (mainGui->isDisassembling && mainGui->decompParams.instructions == instructions)
	{
		wxMessageBox("The file is currently being disassembled", "Can't show disassembly");
		return;
	}

	isa = architecture;
	bytes = instructionBytes;
	instructions = disassembledInstructions;
	numOfInstructions = amountOfInstructions;

	if (!instructions || numOfInstructions == 0)
	{
		return;
	}

	ClearText();

	wxString newLines = "";
	for (int32_t i = 0; i < numOfInstructions; i++)
	{
		newLines += "\n";
	}

	SetReadOnly(false);
	SetText(newLines);
	SetReadOnly(true);

	if (errorAddress != 0)
	{
		int32_t errorIndex = findInstructionByAddress(instructions, numOfInstructions, errorAddress);
		if (errorIndex != -1)
		{
			CenterLine(errorIndex);
			UpdateTextCtrl();
			HighlightLine(errorIndex, RED_INDICATOR, 0);
		}
	}
	else if (centerInstructionIndex != -1)
	{
		CenterLine(centerInstructionIndex);
		UpdateTextCtrl();
		HighlightLine(centerInstructionIndex, YELLOW_INDICATOR, 0);
	}
	else
	{
		int32_t entryPointIndex = findInstructionByAddress(instructions, numOfInstructions, mainGui->entryPoint + mainGui->decompParams.imageBase);
		if (entryPointIndex != -1)
		{
			CenterLine(entryPointIndex);
			UpdateTextCtrl();
			HighlightLine(entryPointIndex, YELLOW_INDICATOR, 0);
		}
	}
}

void DisassemblyTextCtrl::ResetDisassembly()
{
	Initialize(isa, bytes, instructions, numOfInstructions, GetCurrentLine(), 0);
}

void DisassemblyTextCtrl::ShowGoToAddressDialog()
{
	wxTextEntryDialog dlg(this, "", "Go to address");
	if (dlg.ShowModal() == wxID_OK)
	{
		if (numOfInstructions == 0)
		{
			wxMessageBox("No instructions loaded", "Failed to find address");
			return;
		}

		wxString txt = dlg.GetValue();
		uint64_t address = 0;
		if (txt.ToULongLong((wxULongLong_t*)(&address), 16))
		{
			int32_t index = findInstructionByAddressInclusive(instructions, numOfInstructions, address);
			if (index == -1)
			{
				wxMessageBox("Address not found", "Failed to find address");
				return;
			}

			CenterLine(index);

			if (address != instructions[index].address)
			{
				wxMessageBox("Exact address not found", "Failed to find address");
			}

			return;
		}

		wxMessageBox("Not valid hex number", "Failed to find address");
	}
}

void DisassemblyTextCtrl::HighlightLine(int32_t line, enum IndicatorColor color, bool gotoLine)
{
	if (gotoLine)
	{
		CenterLine(line);
		UpdateTextCtrl();
	}

	return JdcTextCtrl::HighlightLine(line, color, 0);
}

void DisassemblyTextCtrl::DisassemblyRightClickOptions(wxContextMenuEvent& e)
{
	wxMenu menu;

	AddDefaultRightClickOptions(&menu);

	const int32_t ID_GO_TO_ADDRESS = 100;
	const int32_t ID_VIEW_INFO = 101;
	const int32_t ID_SET_ASSOCIATED_DECOMPILATION = 102;
	const int32_t ID_UNASSOCIATE_DECOMPILATION = 103;
	const int32_t ID_SET_ASSOCIATED_FUNCTIONS = 104;
	const int32_t ID_UNASSOCIATE_FUNCTIONS = 105;
	const int32_t ID_SET_ASSOCIATED_DATA = 106;
	const int32_t ID_UNASSOCIATE_DATA = 107;
	const int32_t ID_SHOW_UNHANDLED_OPCODES = 108;

	menu.Append(ID_GO_TO_ADDRESS, "Go to address");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		ShowGoToAddressDialog();
		}, ID_GO_TO_ADDRESS);

	int32_t instructionIndex = GetCurrentLine();
	if (instructionIndex < 0 || instructionIndex >= numOfInstructions)
	{
		return;
	}

	uint64_t fileOffset = instructions[instructionIndex].address;
	if (bytes == mainGui->decompParams.fileBytes)
	{
		fileOffset = rvaToFileOffset(mainGui->decompParams.sections, mainGui->decompParams.numOfSections, mainGui->addressability, fileOffset - mainGui->decompParams.imageBase, 0);
	}

	menu.Append(ID_VIEW_INFO, "View info");
	menu.Bind(wxEVT_MENU, [this, fileOffset, instructionIndex](wxCommandEvent&) { mainGui->AddInstructionInfoWindow(&instructions[instructionIndex], isa, bytes, fileOffset); }, ID_VIEW_INFO);

	if (mainGui->decompParams.instructions != instructions)
	{
		PopupMenu(&menu, ScreenToClient(e.GetPosition()));
		return;
	}

	menu.Append(ID_SET_ASSOCIATED_DECOMPILATION, "Set associated decompilation");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		wxArrayString windowCaptions;
		for (int32_t i = 0; i < mainGui->decompilationTextCtrls.size(); i++)
		{
			windowCaptions.push_back(mainGui->decompilationTextCtrls[i]->GetName());
		}
		windowCaptions.push_back("New window");
		wxSingleChoiceDialog choiceDialog(this, "", "Choose a window", windowCaptions);
		if (choiceDialog.ShowModal() != wxID_CANCEL)
		{
			int32_t selection = choiceDialog.GetSelection();
			if (selection == mainGui->decompilationTextCtrls.size())
			{
				decompilationTextCtrl = mainGui->AddDecompilationTextCtrl();
			}
			else
			{
				decompilationTextCtrl = mainGui->decompilationTextCtrls[selection];
			}
		}
		}, ID_SET_ASSOCIATED_DECOMPILATION);

	if (decompilationTextCtrl)
	{
		menu.Append(ID_UNASSOCIATE_DECOMPILATION, "Unassociate " + decompilationTextCtrl->GetName());
		menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
			decompilationTextCtrl->ClearIndicators();
			decompilationTextCtrl = nullptr;
			}, ID_UNASSOCIATE_DECOMPILATION);
	}

	menu.Append(ID_SET_ASSOCIATED_FUNCTIONS, "Set associated functions");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		wxArrayString windowCaptions;
		for (int32_t i = 0; i < mainGui->functionsTextCtrls.size(); i++)
		{
			windowCaptions.push_back(mainGui->functionsTextCtrls[i]->GetName());
		}
		windowCaptions.push_back("New window");
		wxSingleChoiceDialog choiceDialog(this, "", "Choose a window", windowCaptions);
		if (choiceDialog.ShowModal() != wxID_CANCEL)
		{
			int32_t selection = choiceDialog.GetSelection();
			if (selection == mainGui->functionsTextCtrls.size())
			{
				functionsTextCtrl = mainGui->AddFunctionsTextCtrl();
			}
			else
			{
				functionsTextCtrl = mainGui->functionsTextCtrls[selection];
			}
		}
		}, ID_SET_ASSOCIATED_FUNCTIONS);

	if (functionsTextCtrl)
	{
		menu.Append(ID_UNASSOCIATE_FUNCTIONS, "Unassociate " + functionsTextCtrl->GetName());
		menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
			functionsTextCtrl->ClearIndicators();
			functionsTextCtrl = nullptr;
			}, ID_UNASSOCIATE_FUNCTIONS);
	}

	menu.Append(ID_SET_ASSOCIATED_DATA, "Set associated data");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		wxArrayString windowCaptions;
		for (int32_t i = 0; i < mainGui->dataTextCtrls.size(); i++)
		{
			windowCaptions.push_back(mainGui->dataTextCtrls[i]->GetName());
		}
		windowCaptions.push_back("New window");
		wxSingleChoiceDialog choiceDialog(this, "", "Choose a window", windowCaptions);
		if (choiceDialog.ShowModal() != wxID_CANCEL)
		{
			int32_t selection = choiceDialog.GetSelection();
			if (selection == mainGui->dataTextCtrls.size())
			{
				dataTextCtrl = mainGui->AddDataTextCtrl();
			}
			else
			{
				dataTextCtrl = mainGui->dataTextCtrls[selection];
			}
		}
		}, ID_SET_ASSOCIATED_DATA);

	if (dataTextCtrl)
	{
		menu.Append(ID_UNASSOCIATE_DATA, "Unassociate " + dataTextCtrl->GetName());
		menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
			dataTextCtrl->ClearIndicators();
			dataTextCtrl = nullptr;
			}, ID_UNASSOCIATE_DATA);
	}

	menu.Append(ID_SHOW_UNHANDLED_OPCODES, "Show all opcodes not handled in the decopliler");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		mainGui->ShowWindowInAUI(wxAUI_DOCK_NONE, mainGui->logTextCtrl);
		mainGui->logTextCtrl->Freeze();
		bool areAllHandled = true;
		for (int32_t i = 0; i < numOfInstructions; i++)
		{
			if (!isOpcodeImplementedInDecompiler(instructions[i].opcode))
			{
				mainGui->logTextCtrl->Log(wxString::Format("%s at 0x%llX is not handled in the decompiler.", opcodeMnemonicStrs[instructions[i].opcode], instructions[i].address), true);
				areAllHandled = false;
			}
		}

		if (areAllHandled)
		{
			mainGui->logTextCtrl->Log("All opcodes are handled in the decompiler.");
		}
		mainGui->logTextCtrl->Thaw();
		}, ID_SHOW_UNHANDLED_OPCODES);

	PopupMenu(&menu, ScreenToClient(e.GetPosition()));
}

void DisassemblyTextCtrl::OnDisassemblyKeyDown(wxKeyEvent& e)
{
	int32_t key = e.GetKeyCode();
	if ((e.GetModifiers() & wxMOD_CONTROL) != 0 && key != 0)
	{
		if (key == 'G')
		{
			ShowGoToAddressDialog();
		}
	}

	OnKeyDown(e);
	e.Skip();
}

void DisassemblyTextCtrl::OnUpdateDisassemblyUI(wxStyledTextEvent& e)
{
	UpdateTextCtrl();

	if (!HasFocus())
	{
		return;
	}

	ClearIndicators();

	int32_t instructionIndex = GetCurrentLine();
	bool isLineHighlighted = false;

	if (decompilationTextCtrl)
	{
		decompilationTextCtrl->ClearIndicators();
		if (decompilationTextCtrl->currentDecompiledFunc != -1 &&
			instructionIndex >= mainGui->decompParams.functions[decompilationTextCtrl->currentDecompiledFunc].firstInstructionIndex && instructionIndex <= mainGui->decompParams.functions[decompilationTextCtrl->currentDecompiledFunc].lastInstructionIndex)
		{
			for (int32_t i = 0; i < mainGui->decompParams.functions[decompilationTextCtrl->currentDecompiledFunc].numOfLines; i++)
			{
				struct AssociatedInstructions* a = &mainGui->decompParams.functions[decompilationTextCtrl->currentDecompiledFunc].associatedInstructions[i];
				for (int32_t j = 0; j < a->numOfIndexes; j++)
				{
					if (a->indexes[j] == instructionIndex)
					{
						decompilationTextCtrl->HighlightLine(i, PURPLE_INDICATOR, 1);
						break;
					}
				}
			}

			ClearIndicators();
			HighlightLine(instructionIndex, PURPLE_INDICATOR, 0);
			isLineHighlighted = true;
		}
	}

	if (functionsTextCtrl && instructionIndex < numOfInstructions)
	{
		functionsTextCtrl->ClearIndicators();
		int32_t funcIndex = findFunctionByAddressInclusive(&mainGui->decompParams, instructions[instructionIndex].address);
		if (funcIndex != -1)
		{
			functionsTextCtrl->HighlightLine(funcIndex, PURPLE_INDICATOR, 1);
			ClearIndicators();
			HighlightLine(instructionIndex, PURPLE_INDICATOR, 0);
			isLineHighlighted = true;
		}
	}

	if (dataTextCtrl && numOfInstructions > 0)
	{
		uint64_t address = instructions[instructionIndex].address;
		FileSection* section = 0;
		uint64_t fileOffset = rvaToFileOffset(mainGui->decompParams.sections, mainGui->decompParams.numOfSections, mainGui->addressability, address - mainGui->decompParams.imageBase, &section);
		if (section)
		{
			dataTextCtrl->HighlightBytes(fileOffset, instructions[instructionIndex].numOfBytes, PURPLE_INDICATOR);
			ClearIndicators();
			HighlightLine(instructionIndex, PURPLE_INDICATOR, 0);
			isLineHighlighted = true;
		}
	}

	if (highlightSelectedLines && !isLineHighlighted)
	{
		HighlightLine(GetCurrentLine(), YELLOW_INDICATOR, 0);
	}

	HighlightSelectedBraces();
	HighlightSelectionInstances();
}

void DisassemblyTextCtrl::UpdateTextCtrl()
{
	if (!instructions || numOfInstructions == 0)
	{
		return;
	}

	int32_t firstLine = GetFirstVisibleLine();
	int32_t lastLine = firstLine + LinesOnScreen();
	if (GetLineLength(firstLine) != 0 && GetLineLength(lastLine) != 0)
	{
		return;
	}

	firstLine -= 100;
	if (firstLine < 0)
	{
		firstLine = 0;
	}

	lastLine += 100;
	if (lastLine > numOfInstructions)
	{
		lastLine = numOfInstructions;
	}

	SetReadOnly(false);
	Freeze();

	struct JdcStr instructionStrBuffer = initializeJdcStr();
	for (int32_t i = firstLine; i < lastLine; i++)
	{
		int32_t lineLen = GetLineLength(i);
		if (lineLen != 0)
		{
			continue;
		}

		struct FileSection* section = 0;
		uint64_t fileOffset = instructions[i].address;
		if (bytes == mainGui->decompParams.fileBytes)
		{
			fileOffset = rvaToFileOffset(mainGui->decompParams.sections, mainGui->decompParams.numOfSections, mainGui->addressability, instructions[i].address - mainGui->decompParams.imageBase, &section);
		}

		wxString addressInfoStr = wxString::Format("0x%llX %s ", instructions[i].address, section ? section->name.buffer : "");

		if (mainGui->GetDisassemblerSetting(SHOW_INSTRUCTION_BYTES_SETTING))
		{
			for (int32_t j = 0; j < instructions[i].numOfBytes; j++)
			{
				addressInfoStr += wxString::Format("0x%02X ", mainGui->decompParams.fileBytes[fileOffset + j]);
			}
		}
		addressInfoStr[addressInfoStr.Length() - 1] = '\t';

		wxString asmStr = "";
		if (instructionToStr(&instructions[i], mainGui->GetDisassemblerSetting(EVALUATE_IP_SETTING), mainGui->addressability, &instructionStrBuffer))
		{
			asmStr = wxString(instructionStrBuffer.buffer);
		}

		if (instructions[i].opcode == NO_OPCODE)
		{
			asmStr += " ; unrecognized opcode";
		}
		else if (mainGui->hasLoadedFile && instructions[i].address == mainGui->entryPoint + mainGui->decompParams.imageBase)
		{
			asmStr += " ; entry point";
		}

		if (mainGui->decompParams.instructions == instructions)
		{
			uint64_t dst = getJmpDst(&mainGui->decompParams, i);
			if (dst != 0)
			{
				asmStr += wxString::Format(" ; dst: 0x%llX", dst);
			}

			if (mainGui->jumpTables.size() > 0 && instructions[i].opcode == DATA_OPCODE)
			{
				bool foundIndirectTable = false;
				int32_t jumpTableIndex = findJumpTableByAddress(mainGui->jumpTables.data(), mainGui->jumpTables.size(), instructions[i].address, &foundIndirectTable);
				if (jumpTableIndex != -1)
				{
					asmStr += wxString::Format(" ; start of %s table. jmp instruction: 0x%llX", foundIndirectTable ? "indirect" : "jump", mainGui->jumpTables[jumpTableIndex].jmpInstructionAddress);
				}
			}
		}

		InsertText(PositionFromLine(i), addressInfoStr + asmStr);
	}

	freeJdcStr(&instructionStrBuffer);

	ApplyAsmHighlighting();

	Thaw();
	SetReadOnly(true);
}

void DisassemblyTextCtrl::ApplyAsmHighlighting()
{
	for (int32_t i = 0; i < NUM_OF_DISASSEMBLY_COLORS; i++)
	{
		StyleSetForeground(i, mainGui->colorsMenu->disassemblyColors[i]);
	}

	int32_t firstLine = GetFirstVisibleLine();
	int32_t lastLine = firstLine + LinesOnScreen();

	firstLine -= 100;
	if (firstLine < 0)
	{
		firstLine = 0;
	}

	lastLine += 100;
	if (lastLine > numOfInstructions)
	{
		lastLine = numOfInstructions;
	}

	int32_t pos = PositionFromLine(firstLine) + 1;
	wxString disassemblyText = GetValue();
	for (int32_t i = firstLine; i < lastLine; i++)
	{
		struct DisassembledInstruction* instruction = &(instructions[i]);

		int32_t tabPos = disassemblyText.find('\t', pos);
		wxString addressInfoStr = disassemblyText.substr(pos, tabPos - pos);
		wxString asmStr = disassemblyText.substr(tabPos + 1, disassemblyText.find('\n', tabPos) - (tabPos + 1));

		StartStyling(pos);
		SetStyling(addressInfoStr.length(), ADDRESS_ASM_COLOR);

		pos += addressInfoStr.length() + 1;

		StartStyling(pos);
		SetStyling(asmStr.length(), OPERATOR_ASM_COLOR);

		StartStyling(pos);

		int32_t opcodeLen = strlen(opcodeMnemonicStrs[instruction->opcode]) + 1;
		if (instruction->group1Prefix != NONE_LP)
		{
			opcodeLen += strlen(getGroup1PrefixStr(instruction)) + 1;
		}
		SetStyling(opcodeLen, OPCODE_ASM_COLOR);

		bool evaluateIP = mainGui->GetDisassemblerSetting(EVALUATE_IP_SETTING);

		// operands
		int32_t regStart = 0;
		int32_t segStart = 0;
		int32_t ptrSizeStart = 0;
		for (int32_t i = 0; i < instruction->numOfOperands; i++)
		{
			if (instruction->operands[i].type == REGISTER_OPERAND)
			{
				if (!evaluateIP || !isRegisterInstructionPointer(instruction->operands[i].reg))
				{
					wxString regStr = wxString(registerStrs[instruction->operands[i].reg]);
					int32_t loc = asmStr.find(regStr, regStart);
					StartStyling(pos + loc);
					SetStyling(regStr.length(), REGISTER_ASM_COLOR);
					regStart = loc + regStr.length();
				}
			}
			else if (instruction->operands[i].type == MEMORY_OPERAND)
			{
				if (instruction->operands[i].memoryAddress.reg != NO_REG &&
					(!evaluateIP || !isRegisterInstructionPointer(instruction->operands[i].memoryAddress.reg)))
				{
					wxString regStr = wxString(registerStrs[instruction->operands[i].memoryAddress.reg]);
					int32_t loc = asmStr.find(regStr, regStart);
					StartStyling(pos + loc);
					SetStyling(regStr.length(), REGISTER_ASM_COLOR);
					regStart = loc + regStr.length();
				}

				if (instruction->operands[i].memoryAddress.regDisplacement != NO_REG &&
					(!evaluateIP || !isRegisterInstructionPointer(instruction->operands[i].memoryAddress.regDisplacement)))
				{
					wxString regStr = wxString(registerStrs[instruction->operands[i].memoryAddress.regDisplacement]);
					int32_t loc = asmStr.find(regStr, regStart);
					StartStyling(pos + loc);
					SetStyling(regStr.length(), REGISTER_ASM_COLOR);
					regStart = loc + regStr.length();
				}

				if (instruction->operands[i].memoryAddress.regSegment != NO_REG)
				{
					wxString segStr = wxString(registerStrs[instruction->operands[i].memoryAddress.regSegment]) + ":";
					int32_t loc = asmStr.find(segStr, segStart);
					StartStyling(pos + loc);
					SetStyling(segStr.length() - 1, SEGMENT_ASM_COLOR);
					segStart = loc + segStr.length();
				}

				int32_t ptrSize = instruction->operands[i].memoryAddress.ptrSize;
				if (ptrSize != 0)
				{
					wxString sizeStr = wxString(getPtrSizeStr(ptrSize));
					int32_t loc = asmStr.find(sizeStr, ptrSizeStart);
					StartStyling(pos + loc);
					SetStyling(sizeStr.length(), PTR_SIZE_ASM_COLOR);
					ptrSizeStart = loc + sizeStr.length();
				}
			}

			if (i == 0 && instruction->opmask != NO_REG)
			{
				wxString regStr = wxString(registerStrs[instruction->opmask]);
				int32_t loc = asmStr.find(regStr, regStart);
				StartStyling(pos + loc);
				SetStyling(regStr.length(), REGISTER_ASM_COLOR);
				if (instruction->zeroMasking)
				{
					loc = asmStr.find("Z", loc + 1);
					StartStyling(pos + loc);
					SetStyling(1, REGISTER_ASM_COLOR);
				}
			}
		}

		// numbers
		int32_t start = 0;
		while (start < asmStr.length())
		{
			int32_t num = asmStr.find("0x", start);
			if (num != wxNOT_FOUND)
			{
				int32_t end = asmStr.length();
				for (int32_t i = num + 2; i < end; i++)
				{
					if ((asmStr[i] < '0' || asmStr[i] > '9') && (asmStr[i] < 'A' || asmStr[i] > 'F'))
					{
						end = i;
						break;
					}
				}

				StartStyling(pos + num);
				SetStyling(end - num, NUMBER_ASM_COLOR);

				start = end + 1;
			}
			else
			{
				break;
			}
		}

		// comments
		int32_t commentStart = asmStr.find(";", 0);
		if (commentStart != wxNOT_FOUND)
		{
			StartStyling(pos + commentStart);
			SetStyling(asmStr.length() - commentStart, COMMENT_ASM_COLOR);
		}

		pos += asmStr.size();
	}
}