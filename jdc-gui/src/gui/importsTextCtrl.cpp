#include "importsTextCtrl.h"
#include "functionsTextCtrl.h"
#include "mainGui.h"

#include "decompiler/decompiler.h"

ImportsTextCtrl::ImportsTextCtrl(wxWindow* parent, MainGui* mainGuiRef) : JdcTextCtrl(parent, mainGuiRef, "Imports")
{
	EnableLineNumbers();

	Bind(wxEVT_CONTEXT_MENU, &ImportsTextCtrl::ImportsRightClickOptions, this);
	Bind(wxEVT_CHAR_HOOK, &ImportsTextCtrl::OnImportsKeyDown, this);

	ShowAllImports();
}

void ImportsTextCtrl::ShowFindAddressDialog()
{
	wxTextEntryDialog dlg(this, "", "Find address");
	if (dlg.ShowModal() == wxID_OK)
	{
		wxString txt = dlg.GetValue();
		uint64_t address = 0;
		if (txt.ToULongLong((wxULongLong_t*)(&address), 16))
		{
			int32_t index = -1;
			for (int32_t i = 0; i < mainGui->numOfImports; i++)
			{
				if (mainGui->imports[i].address == address)
				{
					index = i;
				}
			}

			if (index == -1)
			{
				wxMessageBox("Address not found", "Failed to find address");
				return;
			}

			CenterLine(index);
			return;
		}

		wxMessageBox("Not valid hex number", "Failed to find address");
	}
}

void ImportsTextCtrl::ImportsRightClickOptions(wxContextMenuEvent& e)
{
	wxMenu menu;

	const int32_t ID_FIND_CODE_REFERENCES = 100;
	const int32_t ID_FIND_ADDRESS = 101;

	int32_t selectedLine = GetCurrentLine();
	if (selectedLine >= 0 && selectedLine < mainGui->decompParams.numOfFunctions)
	{
		struct Function* function = &mainGui->decompParams.functions[selectedLine];

		int32_t pos = GetCurrentPos();
		int32_t start = WordStartPosition(pos, true);
		int32_t end = WordEndPosition(pos, true);
		wxString word = GetTextRange(start, end);
		if (function && word != "")
		{
			if (strcmp(function->name.buffer, word.c_str()) == 0)
			{
				menu.Append(ID_FIND_CODE_REFERENCES, "Find code references to function");
				menu.Bind(wxEVT_MENU, [this, selectedLine, function](wxCommandEvent&) {
					ShowRenameDialog(selectedLine, &function->name);
					uint64_t functionAddress = mainGui->decompParams.instructions[function->firstInstructionIndex].address;
					mainGui->AddCodeReferencesWindow()->FindCodeReferences(functionAddress, 1);
					}, ID_FIND_CODE_REFERENCES);
			}
		}
	}

	menu.Append(ID_FIND_ADDRESS, "Find function by address");
	menu.Bind(wxEVT_MENU, [this](wxCommandEvent&) {
		ShowFindAddressDialog();
		}, ID_FIND_ADDRESS);

	AddDefaultRightClickOptions(&menu);

	PopupMenu(&menu, ScreenToClient(e.GetPosition()));
}

void ImportsTextCtrl::OnImportsKeyDown(wxKeyEvent& e)
{
	int32_t key = e.GetKeyCode();
	if ((e.GetModifiers() & wxMOD_CONTROL) != 0 && key != 0)
	{
		if (key == 'G')
		{
			ShowFindAddressDialog();
		}
	}

	OnKeyDown(e);
	e.Skip();
}

wxString ImportsTextCtrl::GenerateImportDefinition(int32_t importIndex, struct JdcStr* importHeaderBuffer)
{
	struct ImportedFunction* import = &mainGui->imports[importIndex];
	if (!generateFunctionHeader(&import->function, mainGui->GetDecompilerSetting(USE_STD_INT_SETTING), importHeaderBuffer))
	{
		return "";
	}

	sprintfJdc(importHeaderBuffer, true, "; // address: 0x%llX; library name: %s\n", import->address, mainGui->libraryNames[import->libraryNameIndex].buffer);

	return wxString(importHeaderBuffer->buffer);
}

void ImportsTextCtrl::ShowAllImports()
{
	if (mainGui->isAnalyzing)
	{
		wxMessageBox("The file is currently being analyzed", "Can't show imports");
		return;
	}

	ClearText();
	SetReadOnly(false);
	Freeze();

	wxString importsStr = "";
	struct JdcStr importHeaderBuffer = initializeJdcStr();
	for (int32_t i = 0; i < mainGui->numOfImports; i++)
	{
		wxString functionDefinition = GenerateImportDefinition(i, &importHeaderBuffer);
		if (functionDefinition == "")
		{
			freeJdcStr(&importHeaderBuffer);
			return;
		}

		importsStr += functionDefinition;
	}

	freeJdcStr(&importHeaderBuffer);

	SetText(importsStr);
	ApplyImportsHighlighting();
	Thaw();
	SetReadOnly(true);
}

void ImportsTextCtrl::ApplyImportsHighlighting()
{
	for (int32_t i = 0; i < NUM_OF_DECOMP_COLORS; i++)
	{
		StyleSetForeground(i, mainGui->colorsMenu->decompColors[i]);
	}

	wxString text = GetValue();
	int32_t textLength = GetTextLength();

	StartStyling(0);

	int32_t importIndex = 0;
	int32_t lineStart = 0;
	while (lineStart < textLength)
	{
		struct ImportedFunction* import = &mainGui->imports[importIndex];
		int32_t argsStartPos = text.find("(", lineStart);
		int32_t functionNamePos = text.rfind(" ", argsStartPos);
		int32_t callingConventionPos = text.rfind(" ", functionNamePos - 1);
		int32_t argsEndPos = text.find(")", lineStart);

		if (argsStartPos != wxNOT_FOUND && functionNamePos != wxNOT_FOUND && argsEndPos != wxNOT_FOUND)
		{
			int32_t numOfPtrs = 0;
			while (text[callingConventionPos - numOfPtrs - 1] == '*')
			{
				numOfPtrs++;
			}

			StartStyling(lineStart);
			SetStyling(callingConventionPos - lineStart - numOfPtrs, GetPrimitiveTypeColor(import->function.returnType.primitiveType, mainGui->GetDecompilerSetting(USE_STD_INT_SETTING)));

			StartStyling(callingConventionPos);
			SetStyling(functionNamePos - callingConventionPos, PRIMITIVE_DECOMP_COLOR);

			StartStyling(functionNamePos);
			SetStyling(argsStartPos - functionNamePos, IMPORT_DECOMP_COLOR);

			if (argsStartPos + 1 != argsEndPos)
			{
				int32_t argTypePos = argsStartPos + 1;
				int32_t argEndPos = text.find(",", argsStartPos);
				while (argEndPos != wxNOT_FOUND && argEndPos < argsEndPos)
				{
					int32_t argNamePos = text.rfind(" ", argEndPos);

					numOfPtrs = 0;
					while (text[argNamePos - numOfPtrs - 1] == '*')
					{
						numOfPtrs++;
					}

					wxString argName = text.substr(argNamePos + 1, argEndPos - argNamePos - 1);

					StartStyling(argTypePos);
					SetStyling(argNamePos - argTypePos - numOfPtrs, GetPrimitiveTypeColor(GetArgPrimitiveByName(&import->function, argName.c_str().AsChar()), mainGui->GetDecompilerSetting(USE_STD_INT_SETTING)));

					StartStyling(argNamePos);
					SetStyling(argEndPos - argNamePos, ARGUMENT_DECOMP_COLOR);

					argTypePos = argEndPos + 2;
					argEndPos = text.find(",", argTypePos);
				}

				// last argument does not end with a comma
				int32_t lastArgNamePos = text.rfind(" ", argsEndPos);
				StartStyling(lastArgNamePos);
				SetStyling(argsEndPos - lastArgNamePos, ARGUMENT_DECOMP_COLOR);

				numOfPtrs = 0;
				while (text[lastArgNamePos - numOfPtrs - 1] == '*')
				{
					numOfPtrs++;
				}

				wxString lastArgName = text.substr(lastArgNamePos + 1, argsEndPos - lastArgNamePos - 1);

				StartStyling(argTypePos);
				SetStyling(lastArgNamePos - argTypePos - numOfPtrs, GetPrimitiveTypeColor(GetArgPrimitiveByName(&import->function, lastArgName.c_str().AsChar()), mainGui->GetDecompilerSetting(USE_STD_INT_SETTING)));
			}

			int32_t commentStartPos = text.find(";", lineStart) + 1;
			StartStyling(commentStartPos);

			lineStart = text.find("\n", commentStartPos);
			if (lineStart == wxNOT_FOUND)
			{
				SetStyling(text.length() - commentStartPos, COMMENT_DECOMP_COLOR);
				break;
			}

			SetStyling(lineStart - commentStartPos + 1, COMMENT_DECOMP_COLOR);
			importIndex++;
		}
		else
		{
			break;
		}
	}
}