#include "SymbolPickerProjectIo.h"

namespace Upp {

static Value JsonGet(const ValueMap& m, const char *key, const Value& def = Null)
{
	int q = m.Find(key);
	return q >= 0 ? m.GetValue(q) : def;
}

static String ColorToHex(Color c)
{
	if(IsNull(c))
		return String();
	return Format("#%02X%02X%02X", c.GetR(), c.GetG(), c.GetB());
}

static bool HexDigit(int c, int& out)
{
	if(c >= '0' && c <= '9') { out = c - '0'; return true; }
	if(c >= 'a' && c <= 'f') { out = c - 'a' + 10; return true; }
	if(c >= 'A' && c <= 'F') { out = c - 'A' + 10; return true; }
	return false;
}

static Color ColorFromHex(const String& s)
{
	if(IsNull(s) || s.IsEmpty())
		return Null;
	if(s.GetCount() != 7 || s[0] != '#')
		return Null;
	int v[6];
	for(int i = 0; i < 6; ++i)
		if(!HexDigit(s[i + 1], v[i]))
			return Null;
	return Color(v[0] * 16 + v[1], v[2] * 16 + v[3], v[4] * 16 + v[5]);
}

static String IconStyleToString(SymbolPickerIconStyle style)
{
	switch(style) {
	case SymbolPickerIconStyle::Outlined: return "outlined";
	case SymbolPickerIconStyle::Rounded:  return "rounded";
	case SymbolPickerIconStyle::Sharp:    return "sharp";
	}
	return "outlined";
}

static SymbolPickerIconStyle IconStyleFromString(const String& text)
{
	String s = ToLower(TrimBoth(text));
	if(s == "rounded")
		return SymbolPickerIconStyle::Rounded;
	if(s == "sharp")
		return SymbolPickerIconStyle::Sharp;
	return SymbolPickerIconStyle::Outlined;
}

static ValueMap IconRefToJson(const SymbolPickerIconRef& ref)
{
	ValueMap m;
	m.Set("catalog_id", ref.catalog_id);
	m.Set("source_id", ref.source_id);
	m.Set("alias", ref.alias);
	m.Set("size", ref.size);
	m.Set("tint", ColorToHex(ref.tint));
	m.Set("comment", ref.comment);
	if(ref.has_style_override)
		m.Set("style", IconStyleToString(ref.style_override));
	if(!ref.category_override.IsEmpty())
		m.Set("category_override", ref.category_override);
	m.Set("unresolved", ref.unresolved);
	m.Set("marked_used", ref.marked_used);
	m.Set("usage_note", ref.usage_note);
	return m;
}

static SymbolPickerIconRef IconRefFromJson(const ValueMap& m)
{
	SymbolPickerIconRef ref;
	ref.catalog_id = AsString(JsonGet(m, "catalog_id"));
	ref.source_id = AsString(JsonGet(m, "source_id"));
	ref.alias = AsString(JsonGet(m, "alias"));
	ref.size = max(1, (int)JsonGet(m, "size", 48));
	ref.tint = ColorFromHex(AsString(JsonGet(m, "tint")));
	ref.comment = AsString(JsonGet(m, "comment"));
	ref.category_override = AsString(JsonGet(m, "category_override"));
	String style = AsString(JsonGet(m, "style"));
	ref.has_style_override = !TrimBoth(style).IsEmpty();
	ref.style_override = ref.has_style_override ? IconStyleFromString(style) : SymbolPickerIconStyle::Outlined;
	ref.unresolved = (bool)JsonGet(m, "unresolved", false);
	ref.marked_used = (bool)JsonGet(m, "marked_used", false);
	ref.usage_note = AsString(JsonGet(m, "usage_note"));
	return ref;
}

static ValueMap CollectionToJson(const SymbolPickerCollection& collection)
{
	ValueMap m;
	m.Set("name", collection.name);
	m.Set("comment", collection.comment);
	ValueArray items;
	for(const auto& item : collection.items)
		items.Add(IconRefToJson(item));
	m.Set("items", items);
	return m;
}

static SymbolPickerCollection CollectionFromJson(const ValueMap& m)
{
	SymbolPickerCollection collection;
	collection.name = AsString(JsonGet(m, "name"));
	collection.comment = AsString(JsonGet(m, "comment"));
	Value items_v = JsonGet(m, "items");
	if(IsValueArray(items_v)) {
		ValueArray items = items_v;
		for(int i = 0; i < items.GetCount(); ++i) {
			if(IsValueMap(items[i]))
				collection.items.Add(IconRefFromJson((ValueMap)items[i]));
		}
	}
	collection.dirty = false;
	return collection;
}

static String DefaultProjectNameFromPath(const String& path)
{
	String title = GetFileTitle(path);
	return title.EndsWith(".uppicons") ? title.Left(title.GetCount() - 9) : title;
}

bool SaveSymbolPickerProjectJson(const SymbolPickerProject& project, const String& path, String& error)
{
	error.Clear();
	String target = TrimBoth(path);
	if(target.IsEmpty()) {
		error = "Project path is empty.";
		return false;
	}

	ValueMap root;
	root.Set("format", "upp-symbol-picker");
	root.Set("version", 1);
	root.Set("project_name", project.project_name);
	root.Set("comment", project.comment);
	root.Set("output_base_name", project.output_base_name);
	root.Set("symbol_prefix", project.symbol_prefix);
	root.Set("shared_ui_catalog", project.shared_ui_catalog);
	root.Set("export_type", (int)project.default_export_type);
	ValueArray custom_assets;
	String folder = UnixPath(GetFileDirectory(GetFullPath(target)));
	for(const auto& asset : project.custom_assets) {
		ValueMap a;
		a.Set("catalog_id", asset.catalog_id);
		a.Set("display_name", asset.display_name);
		String file = UnixPath(GetFullPath(asset.file_path));
		a.Set("file_path", ToLower(file).StartsWith(ToLower(folder)) ? file.Mid(folder.GetCount()) : file);
		custom_assets.Add(a);
	}
	root.Set("custom_assets", custom_assets);
	root.Set("default_size", max(1, project.default_size));
	root.Set("default_tint", ColorToHex(project.default_tint));
	root.Set("default_style", IconStyleToString(project.default_style));
	root.Set("default_optical_size", project.default_optical_size);
	root.Set("default_filled", project.default_filled);
	root.Set("active_collection_index", project.active_collection_index);

	ValueArray collections;
	for(const auto& collection : project.collections)
		collections.Add(CollectionToJson(collection));
	root.Set("collections", collections);

	if(!SaveFile(target, AsJSON(root, true))) {
		error = Format("Failed to write project JSON: %s", target);
		return false;
	}
	return true;
}

bool LoadSymbolPickerProjectJson(const String& path, SymbolPickerProject& out, String& error)
{
	error.Clear();
	String text = LoadFile(path);
	if(text.IsVoid()) {
		error = Format("Failed to read project JSON: %s", path);
		return false;
	}

	Value parsed = ParseJSON(text);
	if(parsed.IsError() || !IsValueMap(parsed)) {
		error = "Project file is not valid JSON.";
		return false;
	}

	ValueMap root = parsed;
	if(AsString(JsonGet(root, "format")) != "upp-symbol-picker") {
		error = "This is not a SymbolPicker project file.";
		return false;
	}
	if((int)JsonGet(root, "version", 0) != 1) {
		error = "Unsupported SymbolPicker project version.";
		return false;
	}
	Value collections_v = JsonGet(root, "collections");
	if(!IsValueArray(collections_v)) {
		error = "Project file is missing a collections array.";
		return false;
	}

	SymbolPickerProject project;
	project.project_name = AsString(JsonGet(root, "project_name", DefaultProjectNameFromPath(path)));
	project.comment = AsString(JsonGet(root, "comment"));
	project.file_path = path;
	project.output_base_name = AsString(JsonGet(root, "output_base_name", "symbols"));
	project.symbol_prefix = AsString(JsonGet(root, "symbol_prefix", "ICON_"));
	project.shared_ui_catalog = (bool)JsonGet(root, "shared_ui_catalog", false);
	int export_type = (int)JsonGet(root, "export_type", 0);
	project.default_export_type = export_type >= 0 && export_type <= (int)SymbolPickerExportType::UppImlLibrary ? (SymbolPickerExportType)export_type : SymbolPickerExportType::ImageCall;
	Value assets_v = JsonGet(root, "custom_assets");
	if(IsValueArray(assets_v)) {
		ValueArray assets = assets_v;
		for(int i = 0; i < assets.GetCount(); ++i) {
			if(!IsValueMap(assets[i])) continue;
			ValueMap a = assets[i];
			auto& asset = project.custom_assets.Add();
			asset.catalog_id = AsString(JsonGet(a, "catalog_id"));
			asset.display_name = AsString(JsonGet(a, "display_name"));
			String file = AsString(JsonGet(a, "file_path"));
			asset.file_path = GetFullPath(IsFullPath(file) ? file : AppendFileName(GetFileFolder(GetFullPath(path)), file));
		}
	}
	project.default_size = max(1, (int)JsonGet(root, "default_size", 48));
	project.default_tint = ColorFromHex(AsString(JsonGet(root, "default_tint")));
	project.default_style = IconStyleFromString(AsString(JsonGet(root, "default_style", "outlined")));
	project.default_optical_size = (int)JsonGet(root, "default_optical_size", 20) == 48 ? 48 : 20;
	project.default_filled = (bool)JsonGet(root, "default_filled", false);
	project.active_collection_index = (int)JsonGet(root, "active_collection_index", -1);

	ValueArray collections = collections_v;
	for(int i = 0; i < collections.GetCount(); ++i) {
		if(!IsValueMap(collections[i]))
			continue;
		SymbolPickerCollection collection = CollectionFromJson((ValueMap)collections[i]);
		collection.file_path = path;
		project.collections.Add(pick(collection));
	}

	out = pick(project);
	return true;
}

int CountMissingSymbolPickerCustomAssets(const SymbolPickerProject& project)
{
	int missing = 0;
	for(const auto& asset : project.custom_assets)
		if(!FileExists(asset.file_path))
			++missing;
	return missing;
}

static String RelinkFilenameKey(const String& path)
{
	String name = GetFileName(path);
#ifdef PLATFORM_WIN32
	return ToLower(name);
#else
	return name;
#endif
}

int RelinkSymbolPickerCustomAssets(SymbolPickerProject& project, const String& folder)
{
	if(!DirectoryExists(folder))
		return 0;

	// A flat folder can only identify a source uniquely by its filename.
	VectorMap<String, int> missing;
	for(const auto& asset : project.custom_assets)
		if(!FileExists(asset.file_path))
			++missing.GetAdd(RelinkFilenameKey(asset.file_path), 0);

	const String directory = GetFullPath(folder);
	int relinked = 0;
	for(auto& asset : project.custom_assets) {
		if(FileExists(asset.file_path))
			continue;
		const String name = GetFileName(asset.file_path);
		if(name.IsEmpty() || missing.Get(RelinkFilenameKey(asset.file_path), 0) != 1)
			continue;
		const String replacement = AppendFileName(directory, name);
		if(FileExists(replacement)) {
			asset.file_path = replacement;
			++relinked;
		}
	}
	return relinked;
}

bool RunSymbolPickerProjectIoSmokeTests(const SymbolPickerCatalog& catalog, String& error)
{
	error.Clear();
	Vector<const SymbolPickerIconEntry*> valid;
	for(const SymbolPickerIconEntry& icon : catalog.GetIcons()) {
		if(icon.available && valid.GetCount() < 3)
			valid.Add(&icon);
	}
	if(valid.GetCount() < 3) {
		error = "Project IO smoke could not find three valid active-catalog entries.";
		return false;
	}

	SymbolPickerProject project;
	project.project_name = "Smoke Project";
	project.comment = "json smoke";
	project.output_base_name = "smoke_symbols";
	project.symbol_prefix = "SMOKE_";
	project.default_size = 32;
	project.shared_ui_catalog = true;
	project.default_tint = Color(16, 32, 48);
	project.default_style = SymbolPickerIconStyle::Rounded;
	project.active_collection_index = 1;

	SymbolPickerCollection first;
	first.name = "Primary";
	first.comment = "first collection";
	SymbolPickerIconRef first_a;
	first_a.catalog_id = valid[0]->catalog_id;
	first_a.source_id = valid[0]->source_id;
	first_a.alias = "Save";
	first_a.size = 32;
	first_a.tint = Color(80, 90, 100);
	first_a.comment = "primary icon";
	first_a.marked_used = true;
	first_a.usage_note = "Ui/UiButton.cpp";
	first_a.category_override = "action";
	first_a.style_override = SymbolPickerIconStyle::Rounded;
	first_a.has_style_override = true;
	first_a.unresolved = false;
	first.items.Add(first_a);

	SymbolPickerIconRef first_b;
	first_b.catalog_id = valid[1]->catalog_id;
	first_b.source_id = valid[1]->source_id;
	first_b.alias = "Menu";
	first_b.size = 24;
	first_b.tint = Color(10, 20, 30);
	first_b.comment = "menu icon";
	first_b.unresolved = false;
	first.items.Add(first_b);
	project.collections.Add(pick(first));

	SymbolPickerCollection second;
	second.name = "Secondary";
	second.comment = "second collection";
	SymbolPickerIconRef second_a;
	second_a.catalog_id = "legacy/missing_icon/outlined";
	second_a.source_id = "legacy/missing_icon";
	second_a.alias = "Missing";
	second_a.size = 48;
	second_a.tint = Null;
	second_a.comment = "missing icon";
	second_a.unresolved = true;
	second.items.Add(second_a);

	SymbolPickerIconRef second_b;
	second_b.catalog_id = valid[2]->catalog_id;
	second_b.source_id = valid[2]->source_id;
	second_b.alias = "Copy";
	second_b.size = 64;
	second_b.tint = Color(1, 2, 3);
	second_b.comment = "copy icon";
	second_b.unresolved = false;
	second.items.Add(second_b);
	project.collections.Add(pick(second));

	String path = AppendFileName(GetTempPath(), "symbolpicker_project_smoke.symbolpicker");
	String save_error;
	if(!SaveSymbolPickerProjectJson(project, path, save_error)) {
		error = "Project save smoke failed: " + save_error;
		return false;
	}

	SymbolPickerProject loaded;
	String load_error;
	if(!LoadSymbolPickerProjectJson(path, loaded, load_error)) {
		error = "Project load smoke failed: " + load_error;
		return false;
	}

	if(loaded.project_name != project.project_name
		|| loaded.comment != project.comment
		|| loaded.output_base_name != project.output_base_name
		|| loaded.shared_ui_catalog != project.shared_ui_catalog
		|| loaded.symbol_prefix != project.symbol_prefix
		|| loaded.default_size != project.default_size
		|| loaded.default_tint != project.default_tint
		|| loaded.default_style != project.default_style) {
		error = "Loaded project settings do not match saved settings.";
		return false;
	}
	if(loaded.active_collection_index != project.active_collection_index) {
		error = "Loaded active collection index is wrong.";
		return false;
	}
	if(loaded.collections.GetCount() != 2) {
		error = "Loaded project collection count is wrong.";
		return false;
	}
	if(loaded.collections[0].items.GetCount() != 2 || loaded.collections[1].items.GetCount() != 2) {
		error = "Loaded project item count is wrong.";
		return false;
	}
	if(loaded.collections[0].comment != "first collection" || loaded.collections[1].comment != "second collection") {
		error = "Loaded collection comments are wrong.";
		return false;
	}
	if(loaded.collections[0].items[0].catalog_id != valid[0]->catalog_id
		|| loaded.collections[0].items[0].source_id != valid[0]->source_id
		|| loaded.collections[0].items[0].alias != "Save"
		|| loaded.collections[0].items[1].alias != "Menu"
		|| loaded.collections[1].items[0].alias != "Missing"
		|| loaded.collections[1].items[1].alias != "Copy") {
		error = "Loaded project aliases or identities are wrong.";
		return false;
	}
	if(!loaded.collections[0].items[0].marked_used
		|| loaded.collections[0].items[0].usage_note != "Ui/UiButton.cpp"
		|| loaded.collections[0].items[0].comment != "primary icon"
		|| loaded.collections[0].items[1].comment != "menu icon"
		|| loaded.collections[1].items[0].comment != "missing icon"
		|| loaded.collections[1].items[1].comment != "copy icon"
		|| !loaded.collections[0].items[0].has_style_override
		|| loaded.collections[0].items[0].style_override != SymbolPickerIconStyle::Rounded) {
		error = "Loaded project item metadata is wrong.";
		return false;
	}
	if(loaded.collections[0].items[0].size != 32
		|| loaded.collections[0].items[1].size != 24
		|| loaded.collections[1].items[0].size != 48
		|| loaded.collections[1].items[1].size != 64) {
		error = "Loaded project item sizes are wrong.";
		return false;
	}
	if(loaded.collections[0].items[0].tint != Color(80, 90, 100)
		|| loaded.collections[0].items[1].tint != Color(10, 20, 30)
		|| !IsNull(loaded.collections[1].items[0].tint)
		|| loaded.collections[1].items[1].tint != Color(1, 2, 3)) {
		error = "Loaded project item tints are wrong.";
		return false;
	}
	if(!catalog.FindByCatalogId(valid[0]->catalog_id)
		|| !catalog.FindByCatalogId(valid[1]->catalog_id)
		|| !catalog.FindByCatalogId(valid[2]->catalog_id)) {
		error = "Smoke test valid ids are not present in the active catalog.";
		return false;
	}
	if(catalog.FindByCatalogId("legacy/missing_icon/outlined")) {
		error = "Smoke test fake unresolved id unexpectedly exists in the active catalog.";
		return false;
	}
	if(!loaded.collections[1].items[0].unresolved) {
		error = "Loaded fake unresolved item did not stay unresolved.";
		return false;
	}
	// Use the already-written project as a file fixture for the path-only resolver.
	const String name = GetFileName(path);
	const String old_folder = path + ".missing";
	const String old_path = AppendFileName(old_folder, name);
	const String unmatched = AppendFileName(old_folder, name + ".unmatched");
	auto& moved = loaded.custom_assets.Add();
	moved.catalog_id = "custom/moved";
	moved.file_path = old_path;
	moved.display_name = "Moved asset";
	auto& absent = loaded.custom_assets.Add();
	absent.catalog_id = "custom/absent";
	absent.file_path = unmatched;
	const String folder = GetFileFolder(path);
	if(CountMissingSymbolPickerCustomAssets(loaded) != 2 ||
	   RelinkSymbolPickerCustomAssets(loaded, folder) != 1 ||
	   CountMissingSymbolPickerCustomAssets(loaded) != 1 ||
	   loaded.custom_assets[0].catalog_id != "custom/moved" ||
	   loaded.custom_assets[0].display_name != "Moved asset" ||
	   loaded.custom_assets[1].file_path != unmatched ||
	   !FileExists(loaded.custom_assets[0].file_path)) {
		error = "Relinking a folder did not preserve original identities or unresolved files.";
		DeleteFile(path);
		return false;
	}
	loaded.custom_assets[0].file_path = old_path;
	loaded.custom_assets[1].file_path = AppendFileName(old_folder + "-other", name);
	if(RelinkSymbolPickerCustomAssets(loaded, folder) != 0 ||
	   CountMissingSymbolPickerCustomAssets(loaded) != 2) {
		error = "Relinking mapped ambiguous duplicate filenames.";
		DeleteFile(path);
		return false;
	}

	DeleteFile(path);
	return true;
}

}
