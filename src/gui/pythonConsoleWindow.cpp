#include "pythonConsoleWindow.h"
#include "mainGui.h"

PythonConsoleWindow::PythonConsoleWindow(wxWindow* parent, MainGui* mainGuiRef) : wxWindow(parent, wxID_ANY)
{
	mainGui = mainGuiRef;

	SetOwnBackgroundColour(backgroundColor);

	scriptEditorTextCtrl = new JdcTextCtrl(this, mainGui, "Script Editor");
	scriptEditorTextCtrl->EnableLineNumbers();
	scriptEditorTextCtrl->SetReadOnly(false);
	scriptEditorTextCtrl->highlightSelectedLines = false;

	outputTextCtrl = new JdcTextCtrl(this, mainGui, "Output");

	runScriptButton = new wxButton(this, wxID_ANY, "Run Script");
	runScriptButton->SetOwnBackgroundColour(foregroundColor);
	runScriptButton->SetOwnForegroundColour(textColor);
	runScriptButton->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
		ExecuteScript(scriptEditorTextCtrl->GetText());
		});

	vSizer = new wxBoxSizer(wxVERTICAL);
	vSizer->Add(scriptEditorTextCtrl, 1, wxEXPAND | wxALL, 5);
	vSizer->Add(runScriptButton, 0, wxEXPAND | wxALL, 5);
	vSizer->Add(outputTextCtrl, 1, wxEXPAND | wxALL, 5);

	SetSizerAndFit(vSizer);
	SetMinSize(wxSize(200, 200));

	Py_Initialize();
	globalDict = PyDict_New();
}

void PythonConsoleWindow::ExecuteScript(const wxString& script)
{
	outputTextCtrl->ClearText();
	outputTextCtrl->SetReadOnly(false);

	PyObject* stringIO = PyImport_ImportModule("io");
	PyObject* stringIOClass = PyObject_GetAttrString(stringIO, "StringIO");
	PyObject* captureStream = PyObject_CallObject(stringIOClass, NULL);

	PyObject* sysModule = PyImport_ImportModule("sys");
	PyObject* oldStdout = PyObject_GetAttrString(sysModule, "stdout");

	PyObject_SetAttrString(sysModule, "stdout", captureStream);

	PyObject* result = PyRun_String(script.c_str(), Py_file_input, globalDict, globalDict);

	PyObject_SetAttrString(sysModule, "stdout", oldStdout);

	if (result == nullptr)
	{
		PyErr_Print();
		outputTextCtrl->SetText("Error executing script.\n");
	}
	else
	{
		PyObject* getValue = PyObject_GetAttrString(captureStream, "getvalue");
		PyObject* output = PyObject_CallObject(getValue, NULL);
		const char* strOutput = PyUnicode_AsUTF8(output);

		if (!strOutput || strlen(strOutput) == 0)
		{
			outputTextCtrl->SetText("Script executed successfully with no output.\n");
		}
		else
		{
			outputTextCtrl->SetText(strOutput);
		}

		Py_DECREF(result);
		Py_XDECREF(output);
		Py_XDECREF(getValue);
	}

	Py_XDECREF(oldStdout);
	Py_XDECREF(captureStream);
	Py_XDECREF(stringIOClass);
	Py_XDECREF(stringIO);
	Py_XDECREF(sysModule);

	outputTextCtrl->SetReadOnly(true);
}