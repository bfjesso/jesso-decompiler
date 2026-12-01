#pragma once
#include "guiUtils.h"
#include "jdcTextCtrl.h"
#include <python.h>

class MainGui;

class PythonConsoleWindow : public wxWindow
{
public:
	PythonConsoleWindow(wxWindow* parent, MainGui* mainGuiRef);

	MainGui* mainGui = nullptr;

	PyObject* globalDict = nullptr;

	JdcTextCtrl* scriptEditorTextCtrl = nullptr;
	JdcTextCtrl* outputTextCtrl = nullptr;
	wxButton* runScriptButton = nullptr;

	wxBoxSizer* vSizer = nullptr;

	void ExecuteScript(const wxString& script);

	void PrintError();
};