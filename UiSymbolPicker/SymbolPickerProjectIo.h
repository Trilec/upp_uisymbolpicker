#ifndef _Utilities_SymbolPicker_SymbolPickerProjectIo_h_
#define _Utilities_SymbolPicker_SymbolPickerProjectIo_h_

#include "SymbolPickerCatalog.h"
#include "SymbolPickerModel.h"

namespace Upp {

bool SaveSymbolPickerProjectJson(const SymbolPickerProject& project, const String& path, String& error);
bool LoadSymbolPickerProjectJson(const String& path, SymbolPickerProject& out, String& error);
// Count or rebind missing original files in a loaded project. This does not save it.
int CountMissingSymbolPickerCustomAssets(const SymbolPickerProject& project);
int RelinkSymbolPickerCustomAssets(SymbolPickerProject& project, const String& folder);
bool RunSymbolPickerProjectIoSmokeTests(const SymbolPickerCatalog& catalog, String& error);

}

#endif
