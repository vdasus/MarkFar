// Tests: the renderer directly, the plugin as the built DLL with a fake Far.
// Usage: tests.exe <full path of MarkFar.dll>. Exit code 0: all passed.

#include <windows.h>
#include <plugin.hpp>

#include "../src/render.hpp"

#include <chrono>
#include <cstdio>
#include <string>

using markfar::Render;

namespace {

int Failed = 0;
#define CHECK(x) do { if (!(x)) { ++Failed; std::printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #x); } } while (0)

std::wstring Repeat(const wchar_t* s, int n)
{
	std::wstring r;
	for (int i = 0; i < n; ++i) r += s;
	return r;
}

bool Contains(const markfar::Rendered& r, const wchar_t* what)
{
	for (const auto& l : r.lines) if (l.find(what) != std::wstring::npos) return true;
	return false;
}

// --- renderer -------------------------------------------------------------

void TestRenderBasics()
{
	const auto r = Render(L"# Head\n\nSome **bold** text\n", {});
	CHECK(r.lines.size() == 4 && r.lines[0] == L"Head" && r.lines[3] == L"Some bold text");
	CHECK(r.headings.size() == 1 && r.headings[0] == 0);
	CHECK(r.sourceLine.size() == 4 && r.sourceLine[3] == 2);
	CHECK(r.runs.size() == 4 && r.runs[3].size() == 1 && r.runs[3][0].start == 5 && r.runs[3][0].end == 9);
}

// md4c 0.6.0 left a span here that it never entered: Far crashed.
void TestUnbalancedSpan()
{
	CHECK(Contains(Render(L"[a][*b] c*\n\n[*b]: /url\n\nafter\n", {}), L"after"));
}

// Quadratic in md4c 0.6.0: about 0.7 s for this size, 30 ms since.
void TestDeepListWithBlankLines()
{
	const auto start = std::chrono::steady_clock::now();
	const auto r = Render(Repeat(L"- ", 60000) + L"x\n" + Repeat(L"\n", 120000), {});
	CHECK(!r.lines.empty());
	CHECK(std::chrono::steady_clock::now() - start < std::chrono::milliseconds(1000));
}

void TestControlCharacters()
{
	const std::wstring code(L"```\na\0b\x8" L"c\n```\n\nafter\n", 20);
	for (const auto& r : {Render(L"a&#13;b\n\n# H\n", {}), Render(code, {})})
		for (const auto& l : r.lines)
			for (wchar_t ch : l) CHECK(ch >= L' ');
	CHECK(Contains(Render(L"a&#13;b\n", {}), L"a b"));
	CHECK(Contains(Render(code, {}), L"after"));
}

void TestUnwrappedTable()
{
	markfar::RenderOptions o;
	o.wrap = false;
	const auto huge = Render(L"|" + std::wstring(100000, L'a') + L"|b|\n|---|---|\n" + Repeat(L"|a|b|\n", 2000), o);
	size_t size = 0;
	for (const auto& l : huge.lines) size += l.size();
	CHECK(size < 20'000'000);
	const std::wstring cell(500, L'x');
	CHECK(Contains(Render(L"|" + cell + L"|b|\n|---|---|\n|a|b|\n", o), cell.c_str()));   // ordinary tables stay unwrapped
}

// --- fake Far -------------------------------------------------------------

std::wstring Dir;             // scratch folder, the "current folder" of the panel
std::wstring HrcPath;         // Colorer's UserHrcPath
std::wstring Opened;          // file of the last Far.Editor call
constexpr intptr_t EditorId = 7;
constexpr GUID Colorer = {0xd2f36b62, 0xa470, 0x418d, {0x83, 0xa3, 0xed, 0x7a, 0x37, 0x10, 0xe5, 0xb5}};
const HANDLE ColorerSettings = reinterpret_cast<HANDLE>(2);

const wchar_t* WINAPI GetMsg(const GUID*, intptr_t) { return L"msg"; }
intptr_t WINAPI Message(const GUID*, const GUID*, FARMESSAGEFLAGS, const wchar_t*, const wchar_t* const*, size_t, intptr_t) { return 0; }
intptr_t WINAPI AdvControl(const GUID*, ADVANCED_CONTROL_COMMANDS cmd, intptr_t, void* p)
{
	if (cmd == ACTL_GETFARRECT) *static_cast<SMALL_RECT*>(p) = {0, 0, 79, 24};
	return 1;
}
intptr_t WINAPI MacroControl(const GUID*, FAR_MACRO_CONTROL_COMMANDS, intptr_t, void*) { return 1; }
intptr_t WINAPI SettingsControl(HANDLE h, FAR_SETTINGS_CONTROL_COMMANDS cmd, intptr_t, void* p)
{
	if (cmd == SCTL_CREATE)
	{
		auto* c = static_cast<FarSettingsCreate*>(p);
		c->Handle = IsEqualGUID(c->Guid, Colorer) ? ColorerSettings : reinterpret_cast<HANDLE>(1);
		return 1;
	}
	auto* item = static_cast<FarSettingsItem*>(p);
	if (h != ColorerSettings || (cmd != SCTL_GET && cmd != SCTL_SET)) return 0;
	if (cmd == SCTL_GET) item->String = HrcPath.c_str();
	else HrcPath = item->String;
	return 1;
}
intptr_t WINAPI Editor(const wchar_t* file, const wchar_t*, intptr_t, intptr_t, intptr_t, intptr_t, EDITOR_FLAGS, intptr_t, intptr_t, uintptr_t)
{
	Opened = file;
	return EEC_MODIFIED;
}
intptr_t WINAPI EditorControl(intptr_t, EDITOR_CONTROL_COMMANDS cmd, intptr_t size, void* p)
{
	if (cmd == ECTL_GETFILENAME)
	{
		if (p) wcsncpy(static_cast<wchar_t*>(p), Opened.c_str(), size);
		return Opened.size() + 1;
	}
	if (cmd == ECTL_GETINFO)
	{
		auto* ei = static_cast<EditorInfo*>(p);
		ei->EditorID = EditorId;
		ei->WindowSizeX = 80;
	}
	return 1;
}
size_t WINAPI ConvertPath(CONVERTPATHMODES, const wchar_t* src, wchar_t* dest, size_t size)
{
	const std::wstring full = wcschr(src, L':') ? src : Dir + L"\\" + src;
	if (dest && size) wcsncpy(dest, full.c_str(), size);
	return full.size() + 1;
}
int WINAPIV Snprintf(wchar_t* buf, size_t size, const wchar_t* format, ...)
{
	va_list args;
	va_start(args, format);
	const int n = _vsnwprintf(buf, size, format, args);
	va_end(args);
	return n;
}

bool Exists(const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

decltype(&ProcessSynchroEventW) Synchro;
decltype(&ProcessEditorEventW) EditorEvent;
decltype(&OpenW) Open;

// What Colorer's folder setting is after a start of Far.
std::wstring AfterStart(const std::wstring& setting)
{
	HrcPath = setting;
	ProcessSynchroEventInfo info{sizeof(info), SE_COMMONSYNCHRO, reinterpret_cast<void*>(-1)};
	Synchro(&info);
	return HrcPath;
}

void TestColorerFolder(const std::wstring& ours)
{
	CHECK(AfterStart(L"") == ours);
	CHECK(AfterStart(ours) == ours);
	CHECK(AfterStart(L"Q:\\old\\MarkFar\\hrc") == ours);   // the plugin was moved
	CHECK(AfterStart(L"Q:\\offline\\hrc") == L"Q:\\offline\\hrc");

	CreateDirectoryW((Dir + L"\\custom").c_str(), nullptr);
	const std::wstring copy = Dir + L"\\custom\\markfar.hrc";
	for (const std::wstring& setting : {std::wstring(L"%MARKFAR_TEST%\\custom"), L"\"" + Dir + L"\\custom\""})
	{
		DeleteFileW(copy.c_str());
		CHECK(AfterStart(setting) == setting);
		CHECK(Exists(copy));
	}
}

void TestRelativePathAndTempFile()
{
	HANDLE h = CreateFileW((Dir + L"\\note.md").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
	DWORD n = 0;
	WriteFile(h, "# Note\n", 7, &n, nullptr);
	CloseHandle(h);

	Opened.clear();
	OpenCommandLineInfo line{sizeof(line), L"note.md"};
	OpenInfo open{sizeof(open)};
	open.OpenFrom = OPEN_COMMANDLINE;
	open.Data = reinterpret_cast<intptr_t>(&line);
	Open(&open);
	CHECK(Opened.starts_with(Dir + L"\\MarkFar\\note.md."));
	CHECK(Exists(Opened));

	// The fake Far never deletes the file, like Far after a re-render.
	ProcessEditorEventInfo event{sizeof(event), EE_REDRAW, nullptr, EditorId};
	EditorEvent(&event);
	event.Event = EE_CLOSE;
	EditorEvent(&event);
	CHECK(!Exists(Opened));
}

void TestPlugin(const std::wstring& dll)
{
	const HMODULE module = LoadLibraryW(dll.c_str());
	CHECK(module != nullptr);
	if (!module) return;
	auto load = [&](auto& f, const char* name)
	{
		f = reinterpret_cast<std::remove_reference_t<decltype(f)>>(reinterpret_cast<void*>(GetProcAddress(module, name)));
	};
	decltype(&SetStartupInfoW) start;
	load(start, "SetStartupInfoW");
	load(Synchro, "ProcessSynchroEventW");
	load(EditorEvent, "ProcessEditorEventW");
	load(Open, "OpenW");

	wchar_t temp[MAX_PATH + 1]{};
	GetTempPathW(MAX_PATH, temp);
	Dir = std::wstring(temp) + L"MarkFarTests-" + std::to_wstring(GetCurrentProcessId());
	CreateDirectoryW(Dir.c_str(), nullptr);
	SetEnvironmentVariableW(L"MARKFAR_TEST", Dir.c_str());
	SetEnvironmentVariableW(L"TMP", Dir.c_str());

	FarStandardFunctions fsf{sizeof(fsf)};
	fsf.ConvertPath = ConvertPath;
	fsf.snprintf = Snprintf;
	PluginStartupInfo far_{sizeof(far_)};
	far_.ModuleName = dll.c_str();
	far_.GetMsg = GetMsg;
	far_.Message = Message;
	far_.AdvControl = AdvControl;
	far_.MacroControl = MacroControl;
	far_.SettingsControl = SettingsControl;
	far_.Editor = Editor;
	far_.EditorControl = EditorControl;
	far_.FSF = &fsf;
	start(&far_);

	TestColorerFolder(dll.substr(0, dll.find_last_of(L'\\')) + L"\\hrc");
	TestRelativePathAndTempFile();

	for (const wchar_t* f : {L"\\custom\\markfar.hrc", L"\\note.md"}) DeleteFileW((Dir + f).c_str());
	for (const wchar_t* d : {L"\\custom", L"\\MarkFar", L""}) RemoveDirectoryW((Dir + d).c_str());
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
	std::setvbuf(stdout, nullptr, _IONBF, 0);
	if (argc != 2) { std::printf("usage: tests.exe <full path of MarkFar.dll>\n"); return 2; }
	TestRenderBasics();
	TestUnbalancedSpan();
	TestDeepListWithBlankLines();
	TestControlCharacters();
	TestUnwrappedTable();
	TestPlugin(argv[1]);
	std::printf(Failed ? "%d checks FAILED\n" : "All tests passed\n", Failed);
	return Failed ? 1 : 0;
}
