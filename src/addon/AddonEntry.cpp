// Uni2-ModSprites-Addon native UNI2-IM add-on entry point (API v7).
//
// The native DLL installs no hooks and never draws directly; its companion
// menu.lua presents catalog.json through UNI2-IM's public Lua overlay UI and
// writes selection requests. At game start (and whenever the menu or the
// add-on settings change) it scans UNI2-IM/Palettes/<Character>/<Variation>/
// for validated Type B sprite variation packages and materialises the selected
// .cg assets into UNI2-IM/Mods/data/<chrNNN>/<chrNNN>.cg, where UNI2-IM's own
// file override layer picks them up. Gameplay data, .ha6/.pat files and
// pre-existing Mods files are never modified. Diagnostics exports run on a
// low-priority worker thread so the game loop never waits for image encoding.

#include "AddonApi.h"
#include "ModSpritesAddon.h"

#include "sprite/Version.h"

#include <windows.h>

#include <cctype>
#include <new>
#include <string>

namespace {

constexpr const char* kSettingsSection = "Addon.uni2-modsprites-addon";
constexpr const char* kSettingEnabled = "Enabled";
constexpr const char* kSettingVariation = "Variation";
constexpr const char* kToastTitle = "Uni2-ModSprites-Addon";

struct Runtime
{
	const Uni2AddonHost* host = nullptr;
	std::string addonDir;
	bool lastEnabled = true;
	std::string lastSelector;
	DWORD lastPollMs = 0;

	CRITICAL_SECTION diagnosticsLock = {};
	HANDLE diagnosticsThread = nullptr;
	bool diagnosticsRunning = false;
	bool diagnosticsCompleted = false;
	bool diagnosticsOk = false;
	std::string diagnosticsSelector;
	std::string diagnosticsError;
	uni2::addon::DiagnosticsExportReport diagnosticsReport;
};

struct DiagnosticsWorkerJob
{
	Runtime* runtime = nullptr;
	std::string modRoot;
	std::string selector;
	std::string language;
};

Runtime* g_runtime = nullptr;

std::string trim(const std::string& text)
{
	size_t begin = 0;
	while (begin < text.size() && std::isspace(static_cast<unsigned char>(text[begin])) != 0)
		++begin;
	size_t end = text.size();
	while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])) != 0)
		--end;
	return text.substr(begin, end - begin);
}

std::string lowerCopy(std::string text)
{
	for (char& c : text)
		c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
	return text;
}

void HostLog(uni2::addon::LogLevel level, const std::string& message)
{
	if (g_runtime == nullptr || g_runtime->host == nullptr || g_runtime->host->log == nullptr)
		return;
	const std::string line = std::string("Uni2-ModSprites-Addon: ") + message;
	g_runtime->host->log(static_cast<int>(level), line.c_str());
}

void HostToast(int kind, const std::string& title, const std::string& text)
{
	if (g_runtime == nullptr || g_runtime->host == nullptr || g_runtime->host->showToast == nullptr)
		return;
	g_runtime->host->showToast(kind, title.c_str(), text.c_str());
}

std::string readConfigString(const Runtime& runtime, const char* key, const char* fallback)
{
	const char* const supplied = fallback != nullptr ? fallback : "";
	if (runtime.host == nullptr || runtime.host->configGetString == nullptr)
		return supplied;

	char buffer[1024] = {};
	if (!runtime.host->configGetString(kSettingsSection, key, supplied, buffer, sizeof(buffer)))
		return supplied;
	buffer[sizeof(buffer) - 1] = '\0';
	return trim(buffer);
}

bool readEnabled(const Runtime& runtime)
{
	const std::string raw = lowerCopy(readConfigString(runtime, kSettingEnabled, "true"));
	return !(raw == "0" || raw == "false" || raw == "off" || raw == "no");
}

std::string joinPath(const std::string& folder, const char* leaf)
{
	if (folder.empty())
		return std::string(leaf);
	const char last = folder.back();
	if (last == '\\' || last == '/')
		return folder + leaf;
	return folder + "\\" + leaf;
}

void refreshCatalog(Runtime& runtime)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
		return;
	std::string detail;
	if (!uni2::addon::writeVariationCatalog(runtime.host->modRootDir, runtime.addonDir, &HostLog, &detail))
		HostLog(uni2::addon::LogLevel::Error, "catalog refresh failed: " + detail);
}

void applyCurrent(Runtime& runtime)
{
	if (runtime.host == nullptr || runtime.host->modRootDir == nullptr || runtime.host->modRootDir[0] == '\0')
	{
		HostLog(uni2::addon::LogLevel::Error, "host did not provide modRootDir; add-on idle");
		return;
	}

	uni2::addon::ApplyOptions options;
	options.modRoot = runtime.host->modRootDir;
	options.addonDir = runtime.addonDir;
	options.enabled = runtime.lastEnabled;
	options.variationSelector = runtime.lastSelector;

	uni2::addon::ApplyReport report;
	std::string error;
	if (!uni2::addon::applyVariations(options, &HostLog, &HostToast, &report, &error))
		HostLog(uni2::addon::LogLevel::Error, "apply failed: " + error);
}

std::string leafOfPath(const std::string& path)
{
	size_t end = path.size();
	while (end > 1 && (path[end - 1] == '\\' || path[end - 1] == '/'))
		--end;
	const size_t slash = path.find_last_of("\\/", end == 0 ? 0 : end - 1);
	if (slash == std::string::npos || slash + 1 >= end)
		return path.substr(0, end);
	return path.substr(slash + 1, end - slash - 1);
}

// Runs on the diagnostics worker thread. It must not call any host API; the
// result is published under diagnosticsLock and logged/toasted by OnFrame on
// the game thread.
DWORD WINAPI DiagnosticsWorkerProc(LPVOID parameter)
{
	DiagnosticsWorkerJob* const job = static_cast<DiagnosticsWorkerJob*>(parameter);
	if (job == nullptr || job->runtime == nullptr)
		return 0;
	Runtime* const runtime = job->runtime;

	uni2::addon::DiagnosticsExportReport report;
	std::string error;
	bool ok = false;
	try
	{
		ok = uni2::addon::exportVariationDiagnostics(job->modRoot, runtime->addonDir,
			job->selector, job->language, &report, nullptr, nullptr, &error);
	}
	catch (...)
	{
		ok = false;
		error = "unexpected diagnostics export failure";
	}

	EnterCriticalSection(&runtime->diagnosticsLock);
	runtime->diagnosticsOk = ok;
	runtime->diagnosticsReport = report;
	runtime->diagnosticsError = error;
	runtime->diagnosticsSelector = job->selector;
	runtime->diagnosticsCompleted = true;
	LeaveCriticalSection(&runtime->diagnosticsLock);

	delete job;
	return 0;
}

void startDiagnosticsExport(Runtime& runtime, const std::string& selector, const std::string& language)
{
	EnterCriticalSection(&runtime.diagnosticsLock);
	const bool busy = runtime.diagnosticsRunning;
	if (!busy)
		runtime.diagnosticsRunning = true;
	LeaveCriticalSection(&runtime.diagnosticsLock);

	if (busy)
	{
		HostLog(uni2::addon::LogLevel::Warn,
			"diagnostics export already running; request for '" + selector + "' ignored");
		HostToast(2, kToastTitle, "Diagnostics export is already running.");
		return;
	}

	DiagnosticsWorkerJob* const job = new (std::nothrow) DiagnosticsWorkerJob();
	if (job == nullptr)
	{
		EnterCriticalSection(&runtime.diagnosticsLock);
		runtime.diagnosticsRunning = false;
		LeaveCriticalSection(&runtime.diagnosticsLock);
		HostLog(uni2::addon::LogLevel::Error, "diagnostics export failed: out of memory");
		HostToast(3, kToastTitle, "Diagnostics export failed: out of memory");
		return;
	}
	job->runtime = &runtime;
	job->modRoot = runtime.host->modRootDir;
	job->selector = selector;
	job->language = language;

	HANDLE thread = CreateThread(nullptr, 0, &DiagnosticsWorkerProc, job, 0, nullptr);
	if (thread == nullptr)
	{
		delete job;
		EnterCriticalSection(&runtime.diagnosticsLock);
		runtime.diagnosticsRunning = false;
		LeaveCriticalSection(&runtime.diagnosticsLock);
		HostLog(uni2::addon::LogLevel::Error, "diagnostics export failed: cannot start worker thread");
		HostToast(3, kToastTitle, "Diagnostics export failed: cannot start worker thread");
		return;
	}
	SetThreadPriority(thread, THREAD_PRIORITY_BELOW_NORMAL);

	EnterCriticalSection(&runtime.diagnosticsLock);
	runtime.diagnosticsThread = thread;
	LeaveCriticalSection(&runtime.diagnosticsLock);

	HostLog(uni2::addon::LogLevel::Info,
		"diagnostics export started in background for '" + selector + "'");
	HostToast(1, kToastTitle, ("Diagnostics export started: " + selector).c_str());
}

void drainDiagnosticsResult(Runtime& runtime)
{
	bool completed = false;
	bool ok = false;
	std::string selector;
	std::string error;
	uni2::addon::DiagnosticsExportReport report;
	HANDLE thread = nullptr;

	EnterCriticalSection(&runtime.diagnosticsLock);
	if (runtime.diagnosticsCompleted)
	{
		completed = true;
		ok = runtime.diagnosticsOk;
		selector = runtime.diagnosticsSelector;
		error = runtime.diagnosticsError;
		report = runtime.diagnosticsReport;
		runtime.diagnosticsCompleted = false;
		runtime.diagnosticsRunning = false;
		runtime.diagnosticsOk = false;
		runtime.diagnosticsSelector.clear();
		runtime.diagnosticsError.clear();
		runtime.diagnosticsReport = uni2::addon::DiagnosticsExportReport{};
		thread = runtime.diagnosticsThread;
		runtime.diagnosticsThread = nullptr;
	}
	LeaveCriticalSection(&runtime.diagnosticsLock);

	if (!completed)
		return;

	if (thread != nullptr)
	{
		WaitForSingleObject(thread, INFINITE);
		CloseHandle(thread);
	}

	if (!ok)
	{
		const std::string message = "diagnostics export failed for " + selector + ": " + error;
		HostLog(uni2::addon::LogLevel::Error, message);
		HostToast(3, kToastTitle, ("Diagnostics export failed: " + error).c_str());
		return;
	}

	HostLog(uni2::addon::LogLevel::Info,
		"exported diagnostics for " + selector + " to " + report.outputDir + " (" +
		std::to_string(report.spriteCount) + " sprites, " + std::to_string(report.maskCount) + " masks)");
	const std::string folder = leafOfPath(report.outputDir);
	HostToast(1, kToastTitle,
		("Diagnostics exported: " + selector + " -> diagnostics/" + folder).c_str());
}

// Watches for menu requests (apply.request / rescan.request / diagnostics.request) and for changes
// made through the host's add-on settings panel, so selecting a variation in
// the menu applies it without restarting the game. UNI2-IM's Mods watcher then
// picks up the updated .cg override. Diagnostics exports are dispatched to a
// worker thread; OnFrame only consumes the request and drains finished results.
void __stdcall OnFrame(void* user)
{
	Runtime* const runtime = static_cast<Runtime*>(user);
	if (runtime == nullptr || runtime->host == nullptr)
		return;

	try
	{
		drainDiagnosticsResult(*runtime);

		const DWORD now = GetTickCount();
		if (runtime->lastPollMs != 0 && now - runtime->lastPollMs < 400)
			return;
		runtime->lastPollMs = now;

		const bool askedApply = DeleteFileA(joinPath(runtime->addonDir, "apply.request").c_str()) != 0;
		const bool askedRescan = DeleteFileA(joinPath(runtime->addonDir, "rescan.request").c_str()) != 0;

		uni2::addon::DiagnosticsRequest diagnosticsRequest;
		std::string diagnosticsError;
		if (uni2::addon::takeDiagnosticsRequest(runtime->addonDir, diagnosticsRequest, &diagnosticsError))
		{
			startDiagnosticsExport(*runtime, diagnosticsRequest.selector, diagnosticsRequest.language);
		}
		else if (!diagnosticsError.empty())
		{
			HostLog(uni2::addon::LogLevel::Error, "diagnostics request failed: " + diagnosticsError);
			HostToast(3, kToastTitle, ("Diagnostics request failed: " + diagnosticsError).c_str());
		}

		const bool enabled = readEnabled(*runtime);
		const std::string selector = readConfigString(*runtime, kSettingVariation, "");
		const bool changed = enabled != runtime->lastEnabled || selector != runtime->lastSelector;

		if (askedRescan)
			refreshCatalog(*runtime);

		// A rescan also reconciles overrides: a removed package is dropped
		// and new auto-selectable packages are applied immediately.
		if (askedApply || askedRescan || changed)
		{
			runtime->lastEnabled = enabled;
			runtime->lastSelector = selector;
			applyCurrent(*runtime);
		}
	}
	catch (...)
	{
		HostLog(uni2::addon::LogLevel::Error, "unexpected frame callback failure");
	}
}

} // namespace

#if defined(_MSC_VER) && defined(_M_IX86)
// 32-bit MSVC exports undecorated names through Uni2ModSpritesAddon.def,
// which aliases them to the x86 stdcall symbols. Other targets use
// __declspec(dllexport): x64 already has undecorated symbol names and
// MinGW strips the @N suffixes with --kill-at.
#define UNI2_ADDON_EXPORT
#else
#define UNI2_ADDON_EXPORT __declspec(dllexport)
#endif

extern "C" UNI2_ADDON_EXPORT bool __stdcall UNI2_AddonInit(const Uni2AddonHost* host, const char* addonDir)
{
	if (host == nullptr || addonDir == nullptr || addonDir[0] == '\0')
		return false;

	if (host->apiVersion != UNI2_ADDON_API_VERSION)
	{
		if (host->log != nullptr)
		{
			const std::string message = std::string("Uni2-ModSprites-Addon: requires UNI2-IM add-on API ") +
				std::to_string(UNI2_ADDON_API_VERSION) + " (found " + std::to_string(host->apiVersion) +
				"); add-on not loaded";
			host->log(2, message.c_str());
		}
		return false;
	}

	Runtime* const runtime = new (std::nothrow) Runtime();
	if (runtime == nullptr)
		return false;

	InitializeCriticalSection(&runtime->diagnosticsLock);
	g_runtime = runtime;
	runtime->host = host;
	runtime->addonDir = addonDir;

	try
	{
		if (host->modRootDir == nullptr || host->modRootDir[0] == '\0')
		{
			HostLog(uni2::addon::LogLevel::Error, "host did not provide modRootDir; add-on idle");
			return true;
		}

		HostLog(uni2::addon::LogLevel::Info,
			std::string("initializing ") + uni2::kProjectName + " " + uni2::kVersion + " (host API " +
			std::to_string(UNI2_ADDON_API_VERSION) + ", IM " +
			(host->imVersion != nullptr ? host->imVersion : "unknown") + ")");

		runtime->lastEnabled = readEnabled(*runtime);
		runtime->lastSelector = readConfigString(*runtime, kSettingVariation, "");
		runtime->lastPollMs = GetTickCount();
		applyCurrent(*runtime);
		refreshCatalog(*runtime);

		if (host->registerFrameCallback != nullptr)
			host->registerFrameCallback(&OnFrame, runtime);
	}
	catch (...)
	{
		HostLog(uni2::addon::LogLevel::Error, "unexpected initialization failure; add-on idle");
	}

	return true;
}

extern "C" UNI2_ADDON_EXPORT void __stdcall UNI2_AddonShutdown()
{
	Runtime* const runtime = g_runtime;
	if (runtime == nullptr)
		return;

	// The worker uses runtime fields and code from this DLL; wait for it
	// before unloading even if the game is closing during an export.
	EnterCriticalSection(&runtime->diagnosticsLock);
	HANDLE thread = runtime->diagnosticsThread;
	runtime->diagnosticsThread = nullptr;
	LeaveCriticalSection(&runtime->diagnosticsLock);
	if (thread != nullptr)
	{
		WaitForSingleObject(thread, INFINITE);
		CloseHandle(thread);
	}

	try
	{
		HostLog(uni2::addon::LogLevel::Info,
			"shutdown (installed overrides remain in Mods/data until the menu/settings change or the add-on starts again)");
	}
	catch (...)
	{
	}

	g_runtime = nullptr;
	DeleteCriticalSection(&runtime->diagnosticsLock);
	delete runtime;
}
