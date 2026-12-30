#pragma once
#include "guiUtils.h"
#include "jdcTextCtrl.h"

class ImportsTextCtrl : public JdcTextCtrl
{
public:
	ImportsTextCtrl(wxWindow* parent, MainGui* mainGuiRef);

	void ShowFindAddressDialog();

	void ImportsRightClickOptions(wxContextMenuEvent& e);

	void OnImportsKeyDown(wxKeyEvent& e);

	wxString GenerateImportDefinition(int32_t importIndex, struct JdcStr* importHeaderBuffer);

	void ShowAllImports();

	void ApplyImportsHighlighting();
};