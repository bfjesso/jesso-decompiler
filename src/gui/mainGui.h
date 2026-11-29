#pragma once
#include "guiUtils.h"
#include "jdcTabArt.h"
#include "workerThread.h"
#include "settingsWindow.h"
#include "disassemblyTextCtrl.h"
#include "decompilationTextCtrl.h"
#include "functionsTextCtrl.h"
#include "dataTextCtrl.h"
#include "colorsMenu.h"
#include "logTextCtrl.h"
#include "codeReferencesWindow.h"
#include "functionInfoWindow.h"
#include "instructionInfoWindow.h"
#include "../file-handler/fileHandler.h"
#include "../decompiler/decompilationStructs.h"

class MainGui : public wxFrame
{
public:
	MainGui();

	wxMenuBar* menuBar = nullptr;
	SettingsWindow* settingsWindow = nullptr;
	ColorsMenu* colorsMenu = nullptr;

	WorkerThread* workerThread = nullptr;

	LogTextCtrl* logTextCtrl = nullptr;

	std::vector<DisassemblyTextCtrl*> disassemblyTextCtrls;
	int32_t highestDisassemblyTextCtrlNum = 0; // these are used for naming

	std::vector<DecompilationTextCtrl*> decompilationTextCtrls;
	int32_t highestDecompilationTextCtrlNum = 0;

	std::vector<FunctionsTextCtrl*> functionsTextCtrls;
	int32_t highestFunctionsTextCtrlNum = 0;

	std::vector<DataTextCtrl*> dataTextCtrls;
	int32_t highestDataTextCtrlNum = 0;

	wxAuiManager auiManager;
	wxAuiNotebook* auiNotebook;

	bool hasLoadedFile = false;
	wxString currentFilePath = "";
	enum FileFormat fileFormat = UNKNOWN_FF;
	enum InstructionSetArchitecture isa = X86_ISA;
	uint64_t imageBase = 0;
	uint64_t entryPoint = 0;
	uint8_t addressability = 1; // bytes per address

	uint8_t* fileBytes = nullptr;
	uint64_t numOfFileBytes = 0;

	FileSection* sections = nullptr;
	int32_t numOfSections = 0;

	ImportedFunction* imports = nullptr;
	int32_t numOfImports = 0;
	JdcStr* libraryNames = nullptr;
	int32_t numOfLibraries = 0;

	std::vector<DisassembledInstruction> disassembledInstructions;
	std::vector<JumpTable> jumpTables;

	std::vector<Function> functions;

	DecompilationParameters decompParams = { 0 };

	bool isDisassembling = false;
	uint64_t errorAddress = 0;
	bool isAnalyzing = false;

	enum ids
	{
		NotebookID,
		OpenDisassemblyID,
		OpenDecompilationID,
		OpenFunctionsID,
		OpenDataID,
		OpenSectionsViewerID,
		OpenStringsMenuID,
		OpenImportsViewerID,
		OpenFileHeadersMenuID,
		OpenCodeReferencesWindowID,
		OpenCalculatorMenuID,
		OpenBytesDisassemblerID,
		OpenLogID,
		OpenPythonConsoleWindowID,
		OpenSettingsID,
		ResetWindowLayoutID,
		OpenColorsMenuID,
		OpenFileID,
		SaveFileID,
		DisassembleFileID,
		AnalyzeFileID,
		DisassembleFileButtonID,
		AnalyzeFileButtonID
	};

	void ResetWindowLayout();

	void AddFloatingPane(wxWindow* window, wxString caption);

	void OpenSettings(int32_t direction);

	void ShowWindowInAUI(int32_t direction, wxWindow* window);

	DisassemblyTextCtrl* AddDisassemblyTextCtrl();

	DecompilationTextCtrl* AddDecompilationTextCtrl();

	FunctionsTextCtrl* AddFunctionsTextCtrl();

	DataTextCtrl* AddDataTextCtrl();

	CodeReferencesWindow* AddCodeReferencesWindow();

	FunctionInfoWindow* AddFunctionInfoWindow(struct Function* function);

	InstructionInfoWindow* AddInstructionInfoWindow(struct DisassembledInstruction* instruction, enum InstructionSetArchitecture isa, uint8_t* bytes, uint64_t bytesOffset);

	void OnPaneClose(wxAuiManagerEvent& e);

	void OnPageClose(wxAuiNotebookEvent& e);

	void OnTabRightClick(wxAuiNotebookEvent& e);

	void OnMouseRightClick(wxMouseEvent& e);

	void RemoveTextCtrl(wxWindow* window);

	void RefreshVarNames(int32_t functionIndex);

	bool GetDisassemblerSetting(enum DisassemblerSetting setting);

	bool GetDecompilerSetting(enum DecompilerSetting setting);

	void UpdateSettings();

	void AddMenuItem(wxMenu* menu, int32_t id, const char* name, const std::function<void(wxCommandEvent&)>& function);

	void OpenFile();

	void OpenFileFromPath(wxString path);

	void SaveFile();

	enum JdcStatus LoadKnownFile(wxString filePath);

	enum JdcStatus LoadUnknownFile(wxString filePath);

	void DisassembleFile();

	void AnalyzeFile();

	void UpdateDecompParams();

	void ClearData();

	void CloseApp(wxCloseEvent& e);

	wxDECLARE_EVENT_TABLE();
};