#pragma once
#include "guiUtils.h"
#include <wx/stc/stc.h>
#include <python.h>

class MainGui;

class PythonConsoleWindow : public wxWindow
{
public:
	PythonConsoleWindow(wxWindow* parent, MainGui* mainGuiRef);

	MainGui* mainGui = nullptr;

	PyObject* globalDict = nullptr;

	wxStyledTextCtrl* scriptEditorTextCtrl = nullptr;
	wxStyledTextCtrl* outputTextCtrl = nullptr;
	wxButton* runScriptButton = nullptr;

	wxBoxSizer* vSizer = nullptr;

	void ExecuteScript(const wxString& script);
};