#include "SymbolPickerFileActions.h"

#include "SymbolPickerProjectIo.h"
#include "SymbolPickerUppExport.h"
#include "SymbolPickerImlExport.h"
#include "SymbolPickerCustomAssets.h"
#include "SymbolPickerBrowser.h"
#include <Ui/UiOsFileDialog/UiOsFileDialog.h>
#include "SymbolPickerImageRender.h"

namespace Upp {

namespace {

static const char *kProjectExtension = ".symbolpicker";

String StripProjectSuffixes(String path)
{
	String lower = ToLower(path);
	if(lower.EndsWith(".symbolpicker")) {
		path.Trim(path.GetCount() - 13);
		lower = ToLower(path);
	}
	if(lower.EndsWith(".json")) {
		path.Trim(path.GetCount() - 5);
		lower = ToLower(path);
	}
	while(lower.EndsWith(".uppicons")) {
		path.Trim(path.GetCount() - 9);
		lower = ToLower(path);
	}
	return path;
}

String EnsureProjectExtension(String path)
{
	return StripProjectSuffixes(path) + kProjectExtension;
}

String EnsureFileExtension(String path, const String& ext)
{
	if(!ToLower(path).EndsWith(ToLower(ext)))
		path << ext;
	return path;
}

String PreferredDialogDir(const String& current_path)
{
	String dir = current_path.IsEmpty() ? GetCurrentDirectory() : GetFileFolder(current_path);
	if(!DirectoryExists(dir))
		dir = GetCurrentDirectory();
	return dir;
}

String MakeExportScopeName(const SymbolPickerProject& project, SymbolPickerExportScope scope)
{
	String base = TrimBoth(project.output_base_name);
	if(base.IsEmpty())
		base = TrimBoth(project.project_name);
	if(base.IsEmpty())
		base = "symbolpicker_export";
	base = MakeSymbolPickerSafeCppIdentifierSegment(base);
	base << (scope == SymbolPickerExportScope::AllCollections ? "_all" : "_current");
	return ToLower(base);
}

String MakeExportTypeName(SymbolPickerExportType type)
{
	switch(type) {
	case SymbolPickerExportType::CppSnippet: return "cpp";
	case SymbolPickerExportType::UppRawHeader: return "raw";
	case SymbolPickerExportType::UppRleHeader: return "rle";
	case SymbolPickerExportType::UppIml: return "iml";
	case SymbolPickerExportType::UppImlLibrary: return "iml_library";
	case SymbolPickerExportType::PngFiles: return "png";
	case SymbolPickerExportType::SvgFiles: return "svg";
	case SymbolPickerExportType::IconId: return "icon_id";
	case SymbolPickerExportType::ImageCall:
	default: return "image_call";
	}
}

String WarningDetail(const Vector<String>& warnings, const String& folder)
{
	if(warnings.IsEmpty())
		return String();
	String warnings_path = AppendFileName(folder, "_export_warnings.txt");
	String text;
	for(const String& warning : warnings)
		text << warning << '\n';
	if(!SaveFile(warnings_path, text))
		return Format("Warnings: %d", warnings.GetCount());
	return Format("Warnings: %d (see %s)", warnings.GetCount(), GetFileName(warnings_path));
}

} // namespace

void SymbolPickerFileActions::SetContext(SymbolPickerModel* model,
	SymbolPickerCatalog* catalog,
	SymbolPickerCommandStack* commands)
{
	model_ = model;
	catalog_ = catalog;
	commands_ = commands;
}

String SymbolPickerFileActions::BuildProjectDialogTitle(const char* verb) const
{
	String label = model_ ? model_->GetProjectName() : String();
	if(label.IsEmpty())
		label = "SymbolPicker Project";
	return Format("%s %s", verb, label);
}

String SymbolPickerFileActions::MakeExportDefaultExtension() const
{
	if(!model_)
		return ".txt";
	switch(model_->GetExportType()) {
	case SymbolPickerExportType::CppSnippet: return ".cpp";
	case SymbolPickerExportType::UppRawHeader:
	case SymbolPickerExportType::UppRleHeader:
	case SymbolPickerExportType::UppImlLibrary: return ".h";
	case SymbolPickerExportType::UppIml: return ".iml";
	case SymbolPickerExportType::PngFiles:
	case SymbolPickerExportType::SvgFiles:
	case SymbolPickerExportType::IconId:
	case SymbolPickerExportType::ImageCall:
	default: return ".txt";
	}
}

String SymbolPickerFileActions::MakeExportDefaultName(SymbolPickerExportScope scope) const
{
	if(!model_)
		return "symbolpicker_export";
	String base = MakeExportScopeName(model_->ExportProject(), scope);
	switch(model_->GetExportType()) {
	case SymbolPickerExportType::UppRawHeader: base << "_raw"; break;
	case SymbolPickerExportType::UppRleHeader: base << "_rle"; break;
	case SymbolPickerExportType::UppIml: base << "_iml"; break;
	case SymbolPickerExportType::UppImlLibrary: return model_->GetOutputBaseName();
	default: base << '_' << MakeExportTypeName(model_->GetExportType()); break;
	}
	return base;
}

String SymbolPickerFileActions::BuildExportText(SymbolPickerExportScope scope, Vector<String>* warnings) const
{
	if(!model_ || !catalog_)
		return String();

	SymbolPickerProject project = model_->ExportProject();
	project.default_size = model_->GetExportSize();
	Vector<String> local_warnings;
	Vector<String>& warn = warnings ? *warnings : local_warnings;

	switch(model_->GetExportType()) {
	case SymbolPickerExportType::IconId: return BuildIconIdExport(project, *catalog_, scope, &warn);
	case SymbolPickerExportType::CppSnippet: return BuildCppSnippetExport(project, *catalog_, scope, &warn);
	case SymbolPickerExportType::UppRawHeader: return BuildSymbolPickerUppRawHeader(project, *catalog_, scope, &warn);
	case SymbolPickerExportType::UppRleHeader: return BuildSymbolPickerUppRleHeader(project, *catalog_, scope, &warn);
	case SymbolPickerExportType::UppIml: return BuildSymbolPickerUppIml(project, *catalog_, scope, &warn);
	case SymbolPickerExportType::UppImlLibrary:
	case SymbolPickerExportType::PngFiles:
	case SymbolPickerExportType::SvgFiles: return String();
	case SymbolPickerExportType::ImageCall:
	default: return BuildImageCallExport(project, *catalog_, scope, &warn);
	}
}

void SymbolPickerFileActions::ValidateLoadedProject(SymbolPickerProject& project) const
{
	if(project.collections.IsEmpty()) {
		SymbolPickerCollection collection;
		collection.name = "Collection 1";
		collection.file_path = project.file_path;
		project.collections.Add(pick(collection));
		project.active_collection_index = 0;
		return;
	}

	for(auto& collection : project.collections) {
		collection.file_path = project.file_path;
		collection.dirty = false;
		for(auto& item : collection.items)
			item.unresolved = !catalog_ || !catalog_->FindByCatalogId(item.catalog_id) || !catalog_->FindByCatalogId(item.catalog_id)->available;
	}
	if(project.active_collection_index < 0 || project.active_collection_index >= project.collections.GetCount())
		project.active_collection_index = 0;
}

void SymbolPickerFileActions::ShowFileComplete(const String& file_name, const String& folder, const String& detail) const
{
	String message = "[*+110 " + DeQtf(file_name) + "]&[+85 " + DeQtf(folder) + "]";
	if(!detail.IsEmpty())
		message << "&[+80 " << DeQtf(detail) << "]";
	PromptOK(message);
}

bool SymbolPickerFileActions::SaveProject(bool save_as)
{
	if(!model_) {
		Exclamation("No SymbolPicker model is attached.");
		return false;
	}

	String path = model_->GetProjectFilePath();
	if(save_as || path.IsEmpty()) {
		String base_name = path.IsEmpty() ? model_->GetProjectName() : GetFileName(path);
		if(base_name.IsEmpty())
			base_name = "symbolpicker_project";
		path = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Save, BuildProjectDialogTitle("Save"),
			PreferredDialogDir(path), EnsureProjectExtension(base_name), EnsureProjectExtension);
		if(path.IsEmpty())
			return false;
	}
	else
		path = EnsureProjectExtension(path);

	SymbolPickerProject project = model_->ExportProject();
	if(project.project_name.IsEmpty())
		project.project_name = GetFileTitle(path);
	project.file_path = path;
	for(auto& collection : project.collections)
		collection.file_path = path;

	String error;
	if(!SaveSymbolPickerProjectJson(project, path, error)) {
		Exclamation(error);
		return false;
	}
	model_->SetProjectFilePath(path);
	if(model_->GetProjectName().IsEmpty())
		model_->SetProjectName(project.project_name);
	model_->MarkCollectionsSaved();
	ShowFileComplete(GetFileName(path), GetFileFolder(path));
	return true;
}

bool SymbolPickerFileActions::ConfirmSaveChanges()
{
	if(model_)
		for(const auto& collection : model_->GetCollections())
			if(collection.dirty) {
				const int choice = PromptSaveDontSaveCancel("Save changes to the project?");
				return choice == 0 || (choice > 0 && SaveProject());
			}
	return true;
}

bool SymbolPickerFileActions::LoadProject()
{
	if(!model_ || !catalog_ || !commands_) {
		Exclamation("SymbolPicker is not fully wired.");
		return false;
	}
	const String path = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Open,
		BuildProjectDialogTitle("Load"), PreferredDialogDir(model_->GetProjectFilePath()));
	return !path.IsEmpty() && LoadProjectPath(path, true);
}

bool SymbolPickerFileActions::LoadProjectPath(const String& path, bool show_loaded)
{
	if(!model_ || !catalog_ || !commands_)
		return false;
	SymbolPickerProject project;
	const auto read_project = [&] {
		String error;
		if(LoadSymbolPickerProjectJson(path, project, error))
			return true;
		Exclamation(DeQtf(error));
		return false;
	};
	if(!read_project() || !ConfirmSaveChanges())
		return false;
	if(PathIsEqual(path, model_->GetProjectFilePath()) && !read_project())
		return false;
	if(project.project_name.IsEmpty())
		project.project_name = GetFileTitle(path);
	project.file_path = path;

	const int missing = CountMissingSymbolPickerCustomAssets(project);
	int recovered = 0;
	if(missing && PromptYesNo(Format("%d original file%s could not be found.&Choose the folder containing the originals?",
	                                 missing, missing == 1 ? "" : "s"))) {
		const String folder = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Folder,
			"Choose the folder containing the original files", PreferredDialogDir(path));
		if(!folder.IsEmpty())
			recovered = RelinkSymbolPickerCustomAssets(project, folder);
	}

	catalog_->SetCustomAssets(project.custom_assets);
	ValidateLoadedProject(project);
	WhenCatalogChanged();
	if(!model_->LoadProject(project, recovered > 0))
		return false;
	commands_->Clear();
	if(show_loaded || missing) {
		String detail;
		if(missing)
			detail = Format("Recovered: %d   Still missing: %d", recovered,
			                CountMissingSymbolPickerCustomAssets(project));
		if(recovered)
			detail << ". Save the project to keep the updated paths.";
		ShowFileComplete(GetFileName(path), GetFileFolder(path), detail);
	}
	return true;
}

bool SymbolPickerFileActions::ImportCustomAssets()
{
	if(!model_)
		return false;
	UiOsFileDialog dialog;
	dialog.SetTitle("Import SVG or images").SetMode(UiOsFileDialog::Mode::OpenFiles)
	      .SetInitialDirectory(PreferredDialogDir(model_->GetProjectFilePath()))
	      .AddFilter("SVG and images", "*.svg;*.png;*.jpg;*.jpeg;*.bmp;*.gif");
	return dialog.Execute() && ImportCustomFiles(dialog.GetPaths());
}

bool SymbolPickerFileActions::ImportCustomFiles(const Vector<String>& paths)
{
	if(!model_ || !catalog_) return false;
	Vector<SymbolPickerCustomAsset> accepted;
	Vector<String> rejected;
	for(const String& path : paths) {
		if(!IsSymbolPickerAssetFile(path)) { rejected.Add(GetFileName(path)); continue; }
		SymbolPickerIconEntry probe;
		probe.external_file = GetFullPath(path);
		if(RenderSymbolPickerIconImage(probe, 48, Null).IsEmpty()) { rejected.Add(GetFileName(path)); continue; }
		auto& asset = accepted.Add();
		asset.catalog_id = "custom/" + AsString(Random64());
		asset.file_path = probe.external_file;
		asset.display_name = GetFileTitle(path);
	}
	bool added = false;
	for(const auto& asset : accepted) added = model_->AddCustomAsset(asset) || added;
	if(!accepted.IsEmpty()) {
		auto project = model_->ExportProject();
		catalog_->SetCustomAssets(project.custom_assets);
		WhenCatalogChanged();
		model_->SetCurrentCategory(ToLower(GetFileExt(accepted.Top().file_path)) == ".svg" ? "SVG" : "Images");
	}
	if(!rejected.IsEmpty()) Exclamation("Could not read these SVG/image files:\n" + Join(rejected, "\n"));
	return added;
}

bool SymbolPickerFileActions::CopyCurrentExportToClipboard()
{
	if(!model_ || !catalog_) {
		Exclamation("SymbolPicker is not fully wired.");
		return false;
	}
	if(model_->GetExportType() == SymbolPickerExportType::SvgFiles ||
	   model_->GetExportType() == SymbolPickerExportType::PngFiles ||
	   model_->GetExportType() == SymbolPickerExportType::UppImlLibrary) {
		PromptOK("This export type writes files and uses Export.");
		return false;
	}
	const SymbolPickerCollection* collection = model_->GetActiveCollection();
	if(!collection || collection->items.IsEmpty()) {
		PromptOK("No items in the active collection.");
		return false;
	}

	Vector<String> warnings;
	String text = BuildExportText(SymbolPickerExportScope::ActiveCollection, &warnings);
	if(text.IsEmpty()) {
		PromptOK("Nothing exportable in the active collection.");
		return false;
	}
	WriteClipboardText(text);
	PromptOK("Export text copied to clipboard.");
	return true;
}

bool SymbolPickerFileActions::Export(SymbolPickerExportScope scope)
{
	if(!model_ || !catalog_) {
		Exclamation("SymbolPicker is not fully wired.");
		return false;
	}
	switch(model_->GetExportType()) {
	case SymbolPickerExportType::SvgFiles: return ExportSvgFiles(scope);
	case SymbolPickerExportType::PngFiles: return ExportPngFiles(scope);
	case SymbolPickerExportType::UppImlLibrary: return ExportImlLibrary(scope);
	default: return ExportText(scope);
	}
}

bool SymbolPickerFileActions::ExportText(SymbolPickerExportScope scope)
{
	Vector<String> warnings;
	String text = BuildExportText(scope, &warnings);
	if(text.IsEmpty()) {
		PromptOK(scope == SymbolPickerExportScope::AllCollections
			? "No exportable items in all collections."
			: "No exportable items in the active collection.");
		return false;
	}

	const String ext = MakeExportDefaultExtension();
	const String path = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Save,
		BuildProjectDialogTitle("Export"), PreferredDialogDir(model_->GetProjectFilePath()),
		MakeExportDefaultName(scope) + ext,
		[ext](String path) { return EnsureFileExtension(path, ext); });
	if(path.IsEmpty())
		return false;
	if(!SaveFile(path, text)) {
		Exclamation(Format("Could not write export file:\n%s", path));
		return false;
	}
	ShowFileComplete(GetFileName(path), GetFileFolder(path), WarningDetail(warnings, GetFileFolder(path)));
	return true;
}

bool SymbolPickerFileActions::ExportImlLibrary(SymbolPickerExportScope scope)
{
	const String header_path = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Save,
		BuildProjectDialogTitle("Export IML Library"), PreferredDialogDir(model_->GetProjectFilePath()),
		MakeExportDefaultName(scope) + ".h",
		[](String path) { return EnsureFileExtension(path, ".h"); }, ".iml");
	if(header_path.IsEmpty())
		return false;
	String base = GetFileTitle(header_path);
	String iml_path = AppendFileName(GetFileFolder(header_path), base + ".iml");
	SymbolPickerProject project = model_->ExportProject();
	project.default_size = model_->GetExportSize();
	Vector<String> warnings;
	String iml_text, header_text;
	if(!BuildSymbolPickerUppImlLibrary(project, *catalog_, scope, iml_path, iml_text, header_text, &warnings)) {
		PromptOK("No exportable items for the IML library.");
		return false;
	}
	if(!SaveFile(iml_path, iml_text)) {
		Exclamation(Format("Could not write IML file:\n%s", iml_path));
		return false;
	}
	if(!SaveFile(header_path, header_text)) {
		FileDelete(iml_path);
		Exclamation(Format("Could not write library header:\n%s", header_path));
		return false;
	}
	ShowFileComplete(GetFileName(header_path) + " + " + GetFileName(iml_path),
		GetFileFolder(header_path), WarningDetail(warnings, GetFileFolder(header_path)));
	return true;
}

bool SymbolPickerFileActions::ExportSvgFiles(SymbolPickerExportScope scope)
{
	const String output_folder = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Folder,
		BuildProjectDialogTitle(scope == SymbolPickerExportScope::AllCollections ? "Export All SVG" : "Export SVG"),
		PreferredDialogDir(model_->GetProjectFilePath()));
	if(output_folder.IsEmpty())
		return false;
	Vector<String> warnings;
	int written = 0, skipped = 0;
	SymbolPickerProject project = model_->ExportProject();
	project.default_size = model_->GetExportSize();
	if(!ExportSymbolPickerSvgFiles(project, *catalog_, scope, output_folder, &warnings, &written, &skipped)) {
		Exclamation(Format("SVG export finished with issues.\nWritten: %d\nSkipped: %d\nPath: %s", written, skipped, output_folder));
		return false;
	}
	String detail = Format("Written: %d | Skipped: %d", written, skipped);
	String warning_detail = WarningDetail(warnings, output_folder);
	if(!warning_detail.IsEmpty())
		detail << " | " << warning_detail;
	ShowFileComplete(Format("%d SVG file%s", written, written == 1 ? "" : "s"), output_folder, detail);
	return true;
}

bool SymbolPickerFileActions::ExportPngFiles(SymbolPickerExportScope scope)
{
	const String output_folder = BrowseSymbolPickerPath(SymbolPickerBrowseMode::Folder,
		BuildProjectDialogTitle(scope == SymbolPickerExportScope::AllCollections ? "Export All PNG" : "Export PNG"),
		PreferredDialogDir(model_->GetProjectFilePath()));
	if(output_folder.IsEmpty())
		return false;
	Vector<String> warnings;
	int written = 0, skipped = 0;
	SymbolPickerProject project = model_->ExportProject();
	project.default_size = model_->GetExportSize();
	if(!ExportSymbolPickerPngFiles(project, *catalog_, scope, output_folder, &warnings, &written, &skipped)) {
		Exclamation(Format("PNG export finished with issues.\nWritten: %d\nSkipped: %d\nPath: %s", written, skipped, output_folder));
		return false;
	}
	String detail = Format("Written: %d | Skipped: %d", written, skipped);
	String warning_detail = WarningDetail(warnings, output_folder);
	if(!warning_detail.IsEmpty())
		detail << " | " << warning_detail;
	ShowFileComplete(Format("%d PNG file%s", written, written == 1 ? "" : "s"), output_folder, detail);
	return true;
}

} // namespace Upp
