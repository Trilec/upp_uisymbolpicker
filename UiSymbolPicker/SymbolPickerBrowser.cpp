#include "SymbolPickerBrowser.h"
#include <Ui/UiFileBrowser/UiFileBrowser.h>

namespace Upp {
namespace {

class SymbolPickerBrowser : public TopWindow {
public:
	SymbolPickerBrowser(SymbolPickerBrowseMode mode, const String& title, const String& folder,
	                    const String& suggested_name, Function<String(String)> normalize_save,
	                    const String& companion_extension)
		: mode_(mode), normalize_save_(pick(normalize_save)), companion_extension_(companion_extension)
	{
		Title(title).Sizeable().Zoomable();
		SetRect(0, 0, DPI(1050), DPI(650));
		SetMinSize(Size(DPI(650), DPI(435)));
		Add(root_.SizePos());
		root_.SetGap(DPI(7)).SetInset(DPI(9));
		root_.Add(browser_).Expand();
		root_.Add(status_).Fixed(DPI(22));
		root_.Add(actions_).Fixed(DPI(33));
		actions_.SetGap(DPI(7)).SetAlignItems(UiCrossAlign::Center);

		browser_.SetMode(UiFileBrowser::Mode::Simple).SetSequenceGrouping(false)
		        .SetReadOnly(mode_ == SymbolPickerBrowseMode::Open).ShowSelectionFooter(false);
		browser_.WhenError = [this](const String& error) { status_.SetText(error); };
		browser_.WhenFolderChanged = [this](const String&) {
			status_.SetText(String());
			if(mode_ == SymbolPickerBrowseMode::Open)
				filename_.SetTextUtf8(String());
		};
		browser_.WhenSelection = [this](const UiFileBrowserSelection& selection) {
			if(mode_ != SymbolPickerBrowseMode::Folder && selection.IsValid() && !selection.directory)
				filename_.SetTextUtf8(GetFileName(selection.path));
		};
		browser_.WhenAccept = [this](const UiFileBrowserSelection& selection) {
			if(mode_ == SymbolPickerBrowseMode::Open)
				AcceptPath(selection.path);
			else if(mode_ == SymbolPickerBrowseMode::Save && selection.IsValid() && !selection.directory)
				filename_.SetTextUtf8(GetFileName(selection.path));
		};
		browser_.WhenCancel = [this] { RejectBreak(IDCANCEL); };

		if(mode_ != SymbolPickerBrowseMode::Folder) {
			filename_label_.SetText("File name");
			actions_.Add(filename_label_).Fit();
			actions_.Add(filename_).Expand();
			filename_.SetTextUtf8(suggested_name);
			filename_.WhenAction = [this] { AcceptCurrent(); };
		}
		else
			actions_.AddSpacer(1).Expand();
		cancel_.SetText("Cancel");
		accept_.SetText(mode_ == SymbolPickerBrowseMode::Save ? "Save" :
		                mode_ == SymbolPickerBrowseMode::Folder ? "Choose folder" : "Open")
		       .SetCustomStyle(UiTheme::ResolveButton(UiButtonRole::Accent));
		actions_.Add(cancel_).Fixed(DPI(86));
		actions_.Add(accept_).Fixed(DPI(118));
		cancel_.WhenAction = [this] { RejectBreak(IDCANCEL); };
		accept_.WhenAction = [this] { AcceptCurrent(); };

		browser_.SetFolder(DirectoryExists(folder) ? folder : GetCurrentDirectory());
	}

	String Choose()
	{
		return Run() == IDOK ? result_ : String();
	}

private:
	void AcceptCurrent()
	{
		const UiFileBrowserSelection selection = browser_.GetSelection();
		if(mode_ == SymbolPickerBrowseMode::Folder) {
			const String path = selection.IsValid() && selection.directory ? selection.path : browser_.GetFolder();
			AcceptPath(path);
			return;
		}

		const String name = TrimBoth(filename_.GetTextUtf8());
		if(name.IsEmpty()) {
			if(mode_ == SymbolPickerBrowseMode::Open && selection.IsValid()) {
				AcceptPath(selection.path);
				return;
			}
			status_.SetText("Enter a file name.");
			filename_.SetFocus();
			return;
		}
		AcceptPath(NormalizePath(name, browser_.GetFolder()));
	}

	void AcceptPath(String path)
	{
		if(mode_ == SymbolPickerBrowseMode::Folder) {
			if(!DirectoryExists(path)) {
				status_.SetText("Choose an existing folder.");
				return;
			}
		}
		else if(DirectoryExists(path)) {
			browser_.SetFolder(path);
			return;
		}
		else if(mode_ == SymbolPickerBrowseMode::Open) {
			if(!FileExists(path)) {
				status_.SetText("Choose an existing file.");
				return;
			}
		}
		else {
			if(normalize_save_)
				path = normalize_save_(path);
			if(!DirectoryExists(GetFileFolder(path))) {
				status_.SetText("The destination folder does not exist.");
				return;
			}
			if(DirectoryExists(path)) {
				status_.SetText("A folder already uses that name.");
				return;
			}
			Vector<String> existing;
			if(FileExists(path))
				existing.Add(path);
			if(!companion_extension_.IsEmpty()) {
				const String companion = ForceExt(path, companion_extension_);
				if(DirectoryExists(companion)) {
					status_.SetText("A folder already uses the companion file name.");
					return;
				}
				if(FileExists(companion))
					existing.Add(companion);
			}
			if(!existing.IsEmpty() && !PromptYesNo("Replace existing file" +
			   String(existing.GetCount() == 1 ? "?" : "s?") + "&" + DeQtf(Join(existing, "\n"))))
				return;
		}
		result_ = path;
		AcceptBreak(IDOK);
	}

	SymbolPickerBrowseMode mode_;
	Function<String(String)> normalize_save_;
	String companion_extension_;
	String result_;
	UiBoxLayout root_{UiDirection::V}, actions_{UiDirection::H};
	UiFileBrowser browser_;
	UiLabel status_, filename_label_;
	UiLineEdit filename_;
	UiButton cancel_, accept_;
};

} // namespace

String BrowseSymbolPickerPath(SymbolPickerBrowseMode mode, const String& title,
                              const String& folder, const String& suggested_name,
                              Function<String(String)> normalize_save,
                              const String& companion_extension)
{
	SymbolPickerBrowser dialog(mode, title, folder, suggested_name, pick(normalize_save), companion_extension);
	return dialog.Choose();
}

} // namespace Upp
