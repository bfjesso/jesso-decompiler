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

	scriptEditorTextCtrl->SetText("import jdc\ngui = jdc.get_main_gui()\n");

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

	PyRun_SimpleString("import sys, os; sys.path.insert(0, os.getcwd())"); // this adds the current directory to sys.path so jdc can be imported

	PyObject* jdcModule = PyImport_ImportModule("jdc");
	if (jdcModule == nullptr)
	{
		PrintError();
		return;
	}

	PyDict_SetItemString(globalDict, "jdc", jdcModule);

	PyObject* capsule = PyCapsule_New((void*)mainGui, "MainGui*", nullptr);
	if (capsule == nullptr)
	{
		PrintError();
		Py_XDECREF(jdcModule);
		return;
	}

	PyObject* set_main_gui = PyObject_GetAttrString(jdcModule, "set_main_gui");
	if (set_main_gui == nullptr)
	{
		PrintError();
		Py_XDECREF(capsule);
		Py_XDECREF(jdcModule);
		return;
	}
	
	PyObject_CallFunctionObjArgs(set_main_gui, capsule, NULL);

	Py_XDECREF(set_main_gui);
	Py_XDECREF(capsule);
	Py_XDECREF(jdcModule);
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
		PrintError();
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

void PythonConsoleWindow::PrintError()
{
	PyObject* type = nullptr;
	PyObject* value = nullptr;
	PyObject* traceback = nullptr;
	PyErr_Fetch(&type, &value, &traceback);
	PyErr_NormalizeException(&type, &value, &traceback);

	wxString errorMsg = "Error: ";
	if (value)
	{
		PyObject* errorStr = PyObject_Str(value);
		if (errorStr)
		{
			const char* errorTxt = PyUnicode_AsUTF8(errorStr);
			if (errorTxt)
			{
				errorMsg += wxString(errorTxt);
			}

			Py_DECREF(errorStr);
		}
	}

	outputTextCtrl->SetText(errorMsg + "\n");

	Py_XDECREF(type);
	Py_XDECREF(value);
	Py_XDECREF(traceback);
}