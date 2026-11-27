#ifndef _Utilities_SymbolPicker_SymbolPickerBrowser_h_
#define _Utilities_SymbolPicker_SymbolPickerBrowser_h_

#include <Core/Core.h>

namespace Upp {

enum class SymbolPickerBrowseMode { Open, Save, Folder };

// Project and export policy around the shared file browser. A cancelled picker
// returns an empty path. Save canonicalizes the target before confirming it.
String BrowseSymbolPickerPath(SymbolPickerBrowseMode mode, const String& title,
                              const String& folder, const String& suggested_name = String(),
                              Function<String(String)> normalize_save = {},
                              const String& companion_extension = String());

} // namespace Upp

#endif
