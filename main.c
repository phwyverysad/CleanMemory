#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WINVER
#define WINVER 0x0601
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <windows.h>
#include <shellapi.h>
#include <winternl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ntdll.lib")

//
// Application metadata
//
#define APP_NAME    L"CleanMemory"
#define APP_VERSION L"2.0.0"

#define APP_ICON_RESOURCE_ID 100

//
// Exit codes
//
#define EXIT_CODE_OK               0
#define EXIT_CODE_PARTIAL_FAILURE  1
#define EXIT_CODE_PRIVILEGE_ERROR  2
#define EXIT_CODE_USAGE_ERROR      3
#define EXIT_CODE_RUNTIME_ERROR    4

//
// Native NT definitions
//
enum
{
	CM_SYSTEM_FILE_CACHE_INFORMATION = 21,
	CM_SYSTEM_MEMORY_LIST_INFORMATION = 80,
	CM_SYSTEM_COMBINE_PHYSICAL_MEMORY_INFORMATION = 130,
	CM_SYSTEM_REGISTRY_RECONCILIATION_INFORMATION = 155
};

#define CM_STATUS_NOT_IMPLEMENTED        ((NTSTATUS)0xC0000002L)
#define CM_STATUS_INVALID_INFO_CLASS     ((NTSTATUS)0xC0000003L)
#define CM_STATUS_INVALID_PARAMETER      ((NTSTATUS)0xC000000DL)
#define CM_STATUS_NOT_SUPPORTED          ((NTSTATUS)0xC00000BBL)

typedef enum _SYSTEM_MEMORY_LIST_COMMAND
{
	MemoryCaptureAccessedBits = 0,
	MemoryCaptureAndResetAccessedBits = 1,
	MemoryEmptyWorkingSets = 2,
	MemoryFlushModifiedList = 3,
	MemoryPurgeStandbyList = 4,
	MemoryPurgeLowPriorityStandbyList = 5,
	MemoryCommandMax = 6
} SYSTEM_MEMORY_LIST_COMMAND;

typedef struct _SYSTEM_FILECACHE_INFORMATION
{
	SIZE_T CurrentSize;
	SIZE_T PeakSize;
	ULONG PageFaultCount;
	SIZE_T MinimumWorkingSet;
	SIZE_T MaximumWorkingSet;
	SIZE_T CurrentSizeIncludingTransitionInPages;
	SIZE_T PeakSizeIncludingTransitionInPages;
	ULONG TransitionRePurposeCount;
	ULONG Flags;
} SYSTEM_FILECACHE_INFORMATION, *PSYSTEM_FILECACHE_INFORMATION;

typedef struct _MEMORY_COMBINE_INFORMATION_EX
{
	HANDLE Handle;
	SIZE_T PagesCombined;
	ULONG Flags;
} MEMORY_COMBINE_INFORMATION_EX, *PMEMORY_COMBINE_INFORMATION_EX;

NTSYSAPI NTSTATUS NTAPI NtSetSystemInformation(
	_In_ SYSTEM_INFORMATION_CLASS SystemInformationClass,
	_In_reads_bytes_opt_(SystemInformationLength) PVOID SystemInformation,
	_In_ ULONG SystemInformationLength
);

NTSYSAPI NTSTATUS NTAPI RtlGetVersion(
	_Inout_ OSVERSIONINFOW *lpVersionInformation
);

//
// Internal types
//
typedef struct _OS_INFO
{
	DWORD major;
	DWORD minor;
	DWORD build;
} OS_INFO;

typedef struct _PRIVILEGE_STATUS
{
	BOOL profile_single_process;
	BOOL increase_quota;
} PRIVILEGE_STATUS;

typedef struct _MEMORY_SNAPSHOT
{
	MEMORYSTATUSEX status;
	ULONG64 used_bytes;
} MEMORY_SNAPSHOT;

typedef enum _STEP_STATE
{
	STEP_STATE_OK = 0,
	STEP_STATE_SKIPPED,
	STEP_STATE_FAILED
} STEP_STATE;

typedef struct _STEP_RESULT
{
	LPCWSTR name;
	STEP_STATE state;
	NTSTATUS nt_status;
	DWORD win32_error;
	ULONG64 elapsed_ms;
	WCHAR detail[64];
} STEP_RESULT;

typedef VOID (*PFN_CLEAN_STEP)(STEP_RESULT *result, const OS_INFO *os);

typedef struct _STEP_DEFINITION
{
	LPCWSTR name;
	PFN_CLEAN_STEP fn;
} STEP_DEFINITION;

typedef struct _OPTIONS
{
	BOOL quiet;
	BOOL help;
	BOOL version;
	BOOL status;
	BOOL has_unknown;
	WCHAR unknown[128];
} OPTIONS;

#define CLEAN_STEP_COUNT 8

//
// Helpers
//
static VOID FormatBytes(ULONG64 bytes, LPWSTR buffer, size_t buffer_count)
{
	if (bytes >= (1024ULL * 1024ULL * 1024ULL))
	{
		_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"%.2f GB", (double)bytes / (1024.0 * 1024.0 * 1024.0));
	}
	else if (bytes >= (1024ULL * 1024ULL))
	{
		_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"%.2f MB", (double)bytes / (1024.0 * 1024.0));
	}
	else if (bytes >= 1024ULL)
	{
		_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"%.2f KB", (double)bytes / 1024.0);
	}
	else
	{
		_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"%I64u B", bytes);
	}
}

static BOOL ArgEquals(LPCWSTR arg, LPCWSTR option)
{
	return _wcsicmp(arg, option) == 0;
}

//
// OS version detection (RtlGetVersion is not affected by manifest shims)
//
static VOID GetOsInfo(OS_INFO *info)
{
	ZeroMemory(info, sizeof(*info));

	OSVERSIONINFOW version_info;
	ZeroMemory(&version_info, sizeof(version_info));
	version_info.dwOSVersionInfoSize = sizeof(version_info);

	if (NT_SUCCESS(RtlGetVersion(&version_info)))
	{
		info->major = version_info.dwMajorVersion;
		info->minor = version_info.dwMinorVersion;
		info->build = version_info.dwBuildNumber;
	}
}

static BOOL OsIsWindows81OrGreater(const OS_INFO *os)
{
	return (os->major > 6) || (os->major == 6 && os->minor >= 3);
}

static BOOL OsIsWindows10OrGreater(const OS_INFO *os)
{
	return os->major >= 10;
}

static LPCWSTR OsDisplayName(const OS_INFO *os)
{
	if (os->major == 10 && os->minor == 0)
	{
		return (os->build >= 22000) ? L"Windows 11" : L"Windows 10";
	}
	if (os->major == 6 && os->minor == 3)
		return L"Windows 8.1";
	if (os->major == 6 && os->minor == 2)
		return L"Windows 8";
	if (os->major == 6 && os->minor == 1)
		return L"Windows 7";
	if (os->major == 6 && os->minor == 0)
		return L"Windows Vista";
	return L"Windows";
}

//
// Console output
//
static HANDLE g_stdout = NULL;
static BOOL g_stdout_is_console = FALSE;
static BOOL g_console_initialized = FALSE;

static BOOL IsUsableStdHandle(HANDLE handle)
{
	if (handle == NULL || handle == INVALID_HANDLE_VALUE)
		return FALSE;

	SetLastError(ERROR_SUCCESS);
	DWORD type = GetFileType(handle);
	if (type != FILE_TYPE_UNKNOWN)
		return TRUE;

	return GetLastError() == ERROR_SUCCESS;
}

static VOID InitConsoleOutput(VOID)
{
	if (g_console_initialized)
		return;
	g_console_initialized = TRUE;

	HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
	if (!IsUsableStdHandle(handle))
		handle = NULL;

	if (handle == NULL && AttachConsole(ATTACH_PARENT_PROCESS))
	{
		handle = GetStdHandle(STD_OUTPUT_HANDLE);
		if (!IsUsableStdHandle(handle))
		{
			handle = CreateFileW(
				L"CONOUT$",
				GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				NULL,
				OPEN_EXISTING,
				0,
				NULL
			);
		}
	}

	if (handle == NULL || handle == INVALID_HANDLE_VALUE)
		return;

	DWORD mode = 0;
	if (GetConsoleMode(handle, &mode))
	{
		g_stdout = handle;
		g_stdout_is_console = TRUE;
		return;
	}

	SetLastError(ERROR_SUCCESS);
	DWORD type = GetFileType(handle);
	if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE || type == FILE_TYPE_CHAR ||
		(type == FILE_TYPE_UNKNOWN && GetLastError() == ERROR_SUCCESS))
	{
		g_stdout = handle;
		g_stdout_is_console = FALSE;
	}
}

static BOOL ConsoleIsAvailable(VOID)
{
	InitConsoleOutput();
	return g_stdout != NULL;
}

static VOID PrintConsole(_In_z_ _Printf_format_string_ LPCWSTR format, ...)
{
	InitConsoleOutput();
	if (g_stdout == NULL)
		return;

	WCHAR buffer[2048];
	va_list args;
	va_start(args, format);
	_vsnwprintf_s(buffer, ARRAYSIZE(buffer), _TRUNCATE, format, args);
	va_end(args);

	size_t length = wcsnlen(buffer, ARRAYSIZE(buffer));
	if (length == 0)
		return;

	if (g_stdout_is_console)
	{
		DWORD written = 0;
		WriteConsoleW(g_stdout, buffer, (DWORD)length, &written, NULL);
		return;
	}

	int utf8_length = WideCharToMultiByte(CP_UTF8, 0, buffer, (int)length, NULL, 0, NULL, NULL);
	if (utf8_length <= 0)
		return;

	CHAR utf8[8192];
	if (utf8_length > (int)sizeof(utf8))
		utf8_length = (int)sizeof(utf8);

	int converted = WideCharToMultiByte(CP_UTF8, 0, buffer, (int)length, utf8, utf8_length, NULL, NULL);
	if (converted > 0)
	{
		DWORD written = 0;
		WriteFile(g_stdout, utf8, (DWORD)converted, &written, NULL);
	}
}

static BOOL IsInteractiveDesktop(VOID)
{
	DWORD session_id = 0;
	if (!ProcessIdToSessionId(GetCurrentProcessId(), &session_id) || session_id == 0)
		return FALSE;

	HWINSTA station = GetProcessWindowStation();
	if (station == NULL)
		return FALSE;

	USEROBJECTFLAGS flags;
	ZeroMemory(&flags, sizeof(flags));
	DWORD needed = 0;
	if (!GetUserObjectInformationW(station, UOI_FLAGS, &flags, sizeof(flags), &needed))
		return FALSE;

	return (flags.dwFlags & WSF_VISIBLE) != 0;
}

static VOID ShowText(LPCWSTR title, LPCWSTR text, UINT icon_flag, BOOL quiet)
{
	PrintConsole(L"%s", text);

	if (!quiet && !ConsoleIsAvailable() && IsInteractiveDesktop())
	{
		MessageBoxW(NULL, text, title, MB_OK | icon_flag | MB_SETFOREGROUND);
	}
}

//
// Privileges and elevation
//
static BOOL EnablePrivilegeByName(HANDLE token, LPCWSTR privilege_name)
{
	TOKEN_PRIVILEGES tp;
	ZeroMemory(&tp, sizeof(tp));
	tp.PrivilegeCount = 1;
	tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

	if (!LookupPrivilegeValueW(NULL, privilege_name, &tp.Privileges[0].Luid))
		return FALSE;

	SetLastError(ERROR_SUCCESS);
	if (!AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), NULL, NULL))
		return FALSE;

	return GetLastError() == ERROR_SUCCESS;
}

static BOOL IsProcessElevated(VOID)
{
	HANDLE token = NULL;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
		return FALSE;

	TOKEN_ELEVATION elevation;
	ZeroMemory(&elevation, sizeof(elevation));
	DWORD returned_size = 0;
	BOOL ok = GetTokenInformation(
		token,
		TokenElevation,
		&elevation,
		sizeof(elevation),
		&returned_size
	);
	CloseHandle(token);

	return ok && elevation.TokenIsElevated != 0;
}

static BOOL EnableRequiredPrivileges(PRIVILEGE_STATUS *status)
{
	ZeroMemory(status, sizeof(*status));

	HANDLE token = NULL;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token))
		return FALSE;

	status->profile_single_process = EnablePrivilegeByName(token, SE_PROF_SINGLE_PROCESS_NAME);
	status->increase_quota = EnablePrivilegeByName(token, SE_INCREASE_QUOTA_NAME);

	CloseHandle(token);
	return status->profile_single_process && status->increase_quota;
}

//
// Memory snapshot
//
static BOOL CaptureMemorySnapshot(MEMORY_SNAPSHOT *snapshot)
{
	ZeroMemory(snapshot, sizeof(*snapshot));
	snapshot->status.dwLength = sizeof(snapshot->status);

	if (!GlobalMemoryStatusEx(&snapshot->status))
		return FALSE;

	snapshot->used_bytes = snapshot->status.ullTotalPhys - snapshot->status.ullAvailPhys;
	return TRUE;
}

//
// Step result helpers
//
static BOOL IsUnsupportedNtStatus(NTSTATUS status)
{
	return status == CM_STATUS_INVALID_INFO_CLASS ||
		status == CM_STATUS_NOT_SUPPORTED ||
		status == CM_STATUS_NOT_IMPLEMENTED ||
		status == CM_STATUS_INVALID_PARAMETER;
}

static VOID SetNtStepResult(STEP_RESULT *result, NTSTATUS status)
{
	result->nt_status = status;
	if (NT_SUCCESS(status))
		result->state = STEP_STATE_OK;
	else if (IsUnsupportedNtStatus(status))
		result->state = STEP_STATE_SKIPPED;
	else
		result->state = STEP_STATE_FAILED;
}

//
// 1. Working Sets
//
static VOID Step_WorkingSets(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	SYSTEM_MEMORY_LIST_COMMAND command = MemoryEmptyWorkingSets;
	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_MEMORY_LIST_INFORMATION,
		&command,
		(ULONG)sizeof(command)
	);
	SetNtStepResult(result, status);
}

//
// 2. System File Cache
//
static VOID Step_SystemFileCache(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	SYSTEM_FILECACHE_INFORMATION info;
	ZeroMemory(&info, sizeof(info));
	info.MinimumWorkingSet = (SIZE_T)-1;
	info.MaximumWorkingSet = (SIZE_T)-1;

	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_FILE_CACHE_INFORMATION,
		&info,
		(ULONG)sizeof(info)
	);
	SetNtStepResult(result, status);
}

//
// 3. Modified File Cache (flush every fixed/removable volume)
//
static VOID Step_ModifiedFileCache(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	WCHAR drives[512];
	SetLastError(ERROR_SUCCESS);
	DWORD length = GetLogicalDriveStringsW((DWORD)(ARRAYSIZE(drives) - 1), drives);
	if (length == 0 || length >= ARRAYSIZE(drives))
	{
		result->state = STEP_STATE_FAILED;
		result->win32_error = (length >= ARRAYSIZE(drives)) ? ERROR_BUFFER_OVERFLOW : GetLastError();
		return;
	}

	DWORD fixed_count = 0;
	DWORD fixed_flushed = 0;
	DWORD flushed_any = 0;
	DWORD last_error = 0;

	LPCWSTR drive = drives;
	while (*drive != L'\0')
	{
		UINT type = GetDriveTypeW(drive);
		if (type == DRIVE_FIXED || type == DRIVE_REMOVABLE)
		{
			WCHAR volume_path[8] = L"\\\\.\\C:";
			volume_path[4] = drive[0];

			if (type == DRIVE_FIXED)
				fixed_count++;

			HANDLE volume = CreateFileW(
				volume_path,
				GENERIC_READ | GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				NULL,
				OPEN_EXISTING,
				0,
				NULL
			);

			if (volume != INVALID_HANDLE_VALUE)
			{
				if (FlushFileBuffers(volume))
				{
					flushed_any++;
					if (type == DRIVE_FIXED)
						fixed_flushed++;
				}
				else if (type == DRIVE_FIXED)
				{
					last_error = GetLastError();
				}
				CloseHandle(volume);
			}
			else if (type == DRIVE_FIXED)
			{
				last_error = GetLastError();
			}
		}

		drive += wcslen(drive) + 1;
	}

	if ((fixed_count > 0 && fixed_flushed == fixed_count) || (fixed_count == 0 && flushed_any > 0))
	{
		result->state = STEP_STATE_OK;
		_snwprintf_s(
			result->detail,
			ARRAYSIZE(result->detail),
			_TRUNCATE,
			L"ฟลัชแล้ว %lu วอลุ่ม",
			flushed_any
		);
	}
	else
	{
		result->state = STEP_STATE_FAILED;
		result->win32_error = (last_error != 0) ? last_error : ERROR_WRITE_FAULT;
	}
}

//
// 4. Modified Page List
//
static VOID Step_ModifiedPageList(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	SYSTEM_MEMORY_LIST_COMMAND command = MemoryFlushModifiedList;
	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_MEMORY_LIST_INFORMATION,
		&command,
		(ULONG)sizeof(command)
	);
	SetNtStepResult(result, status);
}

//
// 5. Standby List
//
static VOID Step_StandbyList(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	SYSTEM_MEMORY_LIST_COMMAND command = MemoryPurgeStandbyList;
	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_MEMORY_LIST_INFORMATION,
		&command,
		(ULONG)sizeof(command)
	);
	SetNtStepResult(result, status);
}

//
// 6. Standby List (Priority 0)
//
static VOID Step_StandbyPriority0(STEP_RESULT *result, const OS_INFO *os)
{
	UNREFERENCED_PARAMETER(os);

	SYSTEM_MEMORY_LIST_COMMAND command = MemoryPurgeLowPriorityStandbyList;
	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_MEMORY_LIST_INFORMATION,
		&command,
		(ULONG)sizeof(command)
	);
	SetNtStepResult(result, status);
}

//
// 7. Registry Cache (Windows 8.1+)
//
static VOID Step_RegistryCache(STEP_RESULT *result, const OS_INFO *os)
{
	if (!OsIsWindows81OrGreater(os))
	{
		result->state = STEP_STATE_SKIPPED;
		wcsncpy_s(result->detail, ARRAYSIZE(result->detail), L"ต้องใช้ Windows 8.1 ขึ้นไป", _TRUNCATE);
		return;
	}

	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_REGISTRY_RECONCILIATION_INFORMATION,
		NULL,
		0
	);
	SetNtStepResult(result, status);
}

//
// 8. Combine Memory Lists (Windows 10+)
//
static VOID Step_CombineMemoryLists(STEP_RESULT *result, const OS_INFO *os)
{
	if (!OsIsWindows10OrGreater(os))
	{
		result->state = STEP_STATE_SKIPPED;
		wcsncpy_s(result->detail, ARRAYSIZE(result->detail), L"ต้องใช้ Windows 10 ขึ้นไป", _TRUNCATE);
		return;
	}

	MEMORY_COMBINE_INFORMATION_EX combine_info;
	ZeroMemory(&combine_info, sizeof(combine_info));

	NTSTATUS status = NtSetSystemInformation(
		(SYSTEM_INFORMATION_CLASS)CM_SYSTEM_COMBINE_PHYSICAL_MEMORY_INFORMATION,
		&combine_info,
		(ULONG)sizeof(combine_info)
	);
	SetNtStepResult(result, status);
}

static const STEP_DEFINITION kSteps[CLEAN_STEP_COUNT] = {
	{ L"Working Sets",               Step_WorkingSets },
	{ L"System File Cache",          Step_SystemFileCache },
	{ L"Modified File Cache",        Step_ModifiedFileCache },
	{ L"Modified Page List",         Step_ModifiedPageList },
	{ L"Standby List",               Step_StandbyList },
	{ L"Standby List (Priority 0)",  Step_StandbyPriority0 },
	{ L"Registry Cache",             Step_RegistryCache },
	{ L"Combine Memory Lists",       Step_CombineMemoryLists }
};

static VOID RunAllCleanSteps(STEP_RESULT results[CLEAN_STEP_COUNT], const OS_INFO *os)
{
	for (size_t i = 0; i < CLEAN_STEP_COUNT; i++)
	{
		STEP_RESULT *result = &results[i];
		ZeroMemory(result, sizeof(*result));
		result->name = kSteps[i].name;

		ULONGLONG start_tick = GetTickCount64();
		kSteps[i].fn(result, os);
		result->elapsed_ms = (ULONG64)(GetTickCount64() - start_tick);
	}
}

static VOID FormatStepOutcome(const STEP_RESULT *result, LPWSTR buffer, size_t buffer_count)
{
	switch (result->state)
	{
		case STEP_STATE_OK:
			if (result->detail[0] != L'\0')
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"สำเร็จ (%s)", result->detail);
			else
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"สำเร็จ");
			break;

		case STEP_STATE_SKIPPED:
			if (result->detail[0] != L'\0')
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"ข้าม (%s)", result->detail);
			else
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"ข้าม (ไม่รองรับบนระบบนี้)");
			break;

		case STEP_STATE_FAILED:
		default:
			if (result->nt_status != 0)
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"ล้มเหลว (NTSTATUS 0x%08lX)", (ULONG)result->nt_status);
			else if (result->win32_error != 0)
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"ล้มเหลว (Win32 error %lu)", result->win32_error);
			else
				_snwprintf_s(buffer, buffer_count, _TRUNCATE, L"ล้มเหลว");
			break;
	}
}

//
// Tray notification
//
enum
{
	TRAY_TIMER_ID = 1,
	TRAY_BALLOON_TIMEOUT_MS = 6000,
	TRAY_CALLBACK_MESSAGE = WM_USER + 100,
	TRAY_ICON_ID = 1001
};

static volatile BOOL g_tray_done = FALSE;

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg)
	{
		case WM_TIMER:
			if (wParam == TRAY_TIMER_ID)
			{
				g_tray_done = TRUE;
				PostQuitMessage(0);
				return 0;
			}
			break;

		case TRAY_CALLBACK_MESSAGE:
		{
			UINT event_code = LOWORD(lParam);
			if (event_code == NIN_BALLOONUSERCLICK ||
				event_code == NIN_BALLOONHIDE ||
				event_code == NIN_BALLOONTIMEOUT ||
				event_code == NIN_SELECT ||
				event_code == NIN_KEYSELECT ||
				event_code == WM_LBUTTONDOWN ||
				event_code == WM_RBUTTONDOWN ||
				event_code == WM_CONTEXTMENU)
			{
				g_tray_done = TRUE;
				PostQuitMessage(0);
				return 0;
			}
			break;
		}

		case WM_DESTROY:
			g_tray_done = TRUE;
			PostQuitMessage(0);
			return 0;
	}

	return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static BOOL ShowTrayBalloonNotification(LPCWSTR title, LPCWSTR message_text, DWORD info_flags)
{
	const WCHAR kClassName[] = L"CleanMemoryTrayHost";
	HINSTANCE instance = GetModuleHandleW(NULL);

	WNDCLASSEXW wc;
	ZeroMemory(&wc, sizeof(wc));
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = TrayWndProc;
	wc.hInstance = instance;
	wc.lpszClassName = kClassName;

	BOOL class_registered = RegisterClassExW(&wc) != 0;
	if (!class_registered && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
		return FALSE;

	HWND hwnd = CreateWindowExW(
		0,
		kClassName,
		APP_NAME,
		WS_OVERLAPPED,
		0, 0, 0, 0,
		NULL,
		NULL,
		instance,
		NULL
	);

	if (hwnd == NULL)
	{
		if (class_registered)
			UnregisterClassW(kClassName, instance);
		return FALSE;
	}

	HICON icon = (HICON)LoadImageW(
		instance,
		MAKEINTRESOURCEW(APP_ICON_RESOURCE_ID),
		IMAGE_ICON,
		GetSystemMetrics(SM_CXICON),
		GetSystemMetrics(SM_CYICON),
		LR_DEFAULTCOLOR | LR_SHARED
	);
	if (icon == NULL)
		icon = LoadIconW(NULL, IDI_APPLICATION);

	NOTIFYICONDATAW nid;
	ZeroMemory(&nid, sizeof(nid));
	nid.cbSize = sizeof(nid);
	nid.hWnd = hwnd;
	nid.uID = TRAY_ICON_ID;
	nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
	nid.uCallbackMessage = TRAY_CALLBACK_MESSAGE;
	nid.hIcon = icon;
	wcsncpy_s(nid.szTip, ARRAYSIZE(nid.szTip), title, _TRUNCATE);

	BOOL shown = FALSE;
	if (Shell_NotifyIconW(NIM_ADD, &nid))
	{
		nid.uVersion = NOTIFYICON_VERSION_4;
		Shell_NotifyIconW(NIM_SETVERSION, &nid);

		nid.uFlags = NIF_INFO | NIF_REALTIME;
		nid.dwInfoFlags = info_flags | NIIF_LARGE_ICON;
		wcsncpy_s(nid.szInfoTitle, ARRAYSIZE(nid.szInfoTitle), title, _TRUNCATE);
		wcsncpy_s(nid.szInfo, ARRAYSIZE(nid.szInfo), message_text, _TRUNCATE);

		shown = Shell_NotifyIconW(NIM_MODIFY, &nid) != 0;
		if (shown)
		{
			g_tray_done = FALSE;
			if (SetTimer(hwnd, TRAY_TIMER_ID, TRAY_BALLOON_TIMEOUT_MS, NULL) != 0)
			{
				MSG msg;
				while (!g_tray_done && GetMessageW(&msg, NULL, 0, 0) > 0)
				{
					TranslateMessage(&msg);
					DispatchMessageW(&msg);
				}
			}
			else
			{
				Sleep(TRAY_BALLOON_TIMEOUT_MS);
			}
		}

		Shell_NotifyIconW(NIM_DELETE, &nid);
	}

	DestroyWindow(hwnd);
	if (class_registered)
		UnregisterClassW(kClassName, instance);

	return shown;
}

//
// Command-line parsing and informational output
//
static VOID ParseCommandLine(OPTIONS *options)
{
	ZeroMemory(options, sizeof(*options));

	int argc = 0;
	LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	if (argv == NULL)
		return;

	for (int i = 1; i < argc; i++)
	{
		LPCWSTR arg = argv[i];

		if (ArgEquals(arg, L"-silent") || ArgEquals(arg, L"--silent") || ArgEquals(arg, L"/silent") ||
			ArgEquals(arg, L"-quiet") || ArgEquals(arg, L"--quiet") || ArgEquals(arg, L"/quiet") ||
			ArgEquals(arg, L"-q") || ArgEquals(arg, L"/q") || ArgEquals(arg, L"--no-notify"))
		{
			options->quiet = TRUE;
		}
		else if (ArgEquals(arg, L"-h") || ArgEquals(arg, L"-help") || ArgEquals(arg, L"--help") ||
			ArgEquals(arg, L"/help") || ArgEquals(arg, L"-?") || ArgEquals(arg, L"/?"))
		{
			options->help = TRUE;
		}
		else if (ArgEquals(arg, L"-version") || ArgEquals(arg, L"--version") || ArgEquals(arg, L"/version"))
		{
			options->version = TRUE;
		}
		else if (ArgEquals(arg, L"-status") || ArgEquals(arg, L"--status") || ArgEquals(arg, L"/status"))
		{
			options->status = TRUE;
		}
		else if (!options->has_unknown)
		{
			options->has_unknown = TRUE;
			wcsncpy_s(options->unknown, ARRAYSIZE(options->unknown), arg, _TRUNCATE);
		}
	}

	LocalFree(argv);
}

static VOID BuildUsageText(LPWSTR buffer, size_t buffer_count)
{
	_snwprintf_s(
		buffer,
		buffer_count,
		_TRUNCATE,
		L"%s v%s - ล้างหน่วยความจำระบบสำหรับ Windows\r\n"
		L"\r\n"
		L"การใช้งาน:\r\n"
		L"  CleanMemory.exe [ตัวเลือก]\r\n"
		L"\r\n"
		L"ตัวเลือก:\r\n"
		L"  -silent, --silent, -quiet, --quiet, -q, /q\r\n"
		L"      โหมดเงียบ: ไม่แสดงแจ้งเตือนมุมขวาล่าง\r\n"
		L"  -status, --status\r\n"
		L"      แสดงสถานะหน่วยความจำปัจจุบันแล้วจบการทำงาน (ไม่ล้างหน่วยความจำ)\r\n"
		L"  -h, -help, --help, -?, /?\r\n"
		L"      แสดงข้อความช่วยเหลือนี้\r\n"
		L"  -version, --version\r\n"
		L"      แสดงเวอร์ชันของโปรแกรม\r\n"
		L"\r\n"
		L"หมายเหตุ:\r\n"
		L"  * การล้างหน่วยความจำต้องใช้สิทธิ์ Administrator\r\n"
		L"  * รองรับตัวเลือกแบบขีดเดียว (-silent) และสองขีด (--silent)\r\n"
		L"  * เป้าหมายระบบ: Windows 7 ขึ้นไป (x64)\r\n"
		L"\r\n"
		L"รหัสออก (Exit codes):\r\n"
		L"  0 = สำเร็จ\r\n"
		L"  1 = ล้างสำเร็จบางส่วน (มีขั้นตอนที่ล้มเหลว)\r\n"
		L"  2 = สิทธิ์ไม่เพียงพอ\r\n"
		L"  3 = ตัวเลือกไม่ถูกต้อง\r\n"
		L"  4 = ข้อผิดพลาดร้ายแรง\r\n",
		APP_NAME,
		APP_VERSION
	);
}

static BOOL BuildStatusText(LPWSTR buffer, size_t buffer_count, const OS_INFO *os)
{
	MEMORY_SNAPSHOT snapshot;
	if (!CaptureMemorySnapshot(&snapshot))
	{
		_snwprintf_s(
			buffer,
			buffer_count,
			_TRUNCATE,
			L"ไม่สามารถอ่านสถานะหน่วยความจำได้ (Win32 error %lu)\r\n",
			GetLastError()
		);
		return FALSE;
	}

	WCHAR total[64];
	WCHAR used[64];
	WCHAR available[64];
	FormatBytes(snapshot.status.ullTotalPhys, total, ARRAYSIZE(total));
	FormatBytes(snapshot.used_bytes, used, ARRAYSIZE(used));
	FormatBytes(snapshot.status.ullAvailPhys, available, ARRAYSIZE(available));

	DWORD load = snapshot.status.dwMemoryLoad;
	DWORD available_percent = (load <= 100) ? (100 - load) : 0;

	_snwprintf_s(
		buffer,
		buffer_count,
		_TRUNCATE,
		L"================================================================\r\n"
		L"  %s v%s - สถานะหน่วยความจำ\r\n"
		L"================================================================\r\n"
		L"  ระบบปฏิบัติการ     : %s (%lu.%lu.%lu)\r\n"
		L"  หน่วยความจำทั้งหมด : %s\r\n"
		L"  ใช้งานอยู่         : %s (%lu%%)\r\n"
		L"  ว่าง               : %s (%lu%%)\r\n"
		L"================================================================\r\n",
		APP_NAME,
		APP_VERSION,
		OsDisplayName(os),
		os->major,
		os->minor,
		os->build,
		total,
		used,
		load,
		available,
		available_percent
	);

	return TRUE;
}

//
// Application entry point
//
int APIENTRY wWinMain(
	HINSTANCE hInstance,
	HINSTANCE hPrevInstance,
	LPWSTR lpCmdLine,
	int nShowCmd
)
{
	UNREFERENCED_PARAMETER(hInstance);
	UNREFERENCED_PARAMETER(hPrevInstance);
	UNREFERENCED_PARAMETER(lpCmdLine);
	UNREFERENCED_PARAMETER(nShowCmd);

	InitConsoleOutput();

	OS_INFO os;
	GetOsInfo(&os);

	OPTIONS options;
	ParseCommandLine(&options);

	if (options.has_unknown)
	{
		WCHAR usage[4096];
		BuildUsageText(usage, ARRAYSIZE(usage));

		WCHAR message[4608];
		_snwprintf_s(
			message,
			ARRAYSIZE(message),
			_TRUNCATE,
			L"ไม่รู้จักตัวเลือก: %s\r\n\r\n%s",
			options.unknown,
			usage
		);
		ShowText(APP_NAME, message, MB_ICONERROR, options.quiet);
		return EXIT_CODE_USAGE_ERROR;
	}

	if (options.help)
	{
		WCHAR usage[4096];
		BuildUsageText(usage, ARRAYSIZE(usage));
		ShowText(APP_NAME L" - Help", usage, MB_ICONINFORMATION, options.quiet);
		return EXIT_CODE_OK;
	}

	if (options.version)
	{
		WCHAR message[128];
		_snwprintf_s(message, ARRAYSIZE(message), _TRUNCATE, L"%s v%s\r\n", APP_NAME, APP_VERSION);
		ShowText(APP_NAME, message, MB_ICONINFORMATION, options.quiet);
		return EXIT_CODE_OK;
	}

	if (options.status)
	{
		WCHAR status_text[2048];
		BOOL status_ok = BuildStatusText(status_text, ARRAYSIZE(status_text), &os);
		ShowText(
			APP_NAME L" - Status",
			status_text,
			status_ok ? MB_ICONINFORMATION : MB_ICONERROR,
			options.quiet
		);
		return status_ok ? EXIT_CODE_OK : EXIT_CODE_RUNTIME_ERROR;
	}

	if (!IsProcessElevated())
	{
		WCHAR message[512];
		_snwprintf_s(
			message,
			ARRAYSIZE(message),
			_TRUNCATE,
			L"ต้องใช้สิทธิ์ Administrator ในการล้างหน่วยความจำ\r\n"
			L"กรุณาคลิกขวาที่ %s.exe แล้วเลือก \"Run as administrator\"\r\n",
			APP_NAME
		);
		ShowText(APP_NAME L" - ต้องใช้สิทธิ์ Administrator", message, MB_ICONERROR, options.quiet);
		return EXIT_CODE_PRIVILEGE_ERROR;
	}

	PRIVILEGE_STATUS privileges;
	if (!EnableRequiredPrivileges(&privileges))
	{
		LPCWSTR missing = L"SeProfileSingleProcessPrivilege, SeIncreaseQuotaPrivilege";
		if (!privileges.profile_single_process && privileges.increase_quota)
			missing = L"SeProfileSingleProcessPrivilege";
		else if (privileges.profile_single_process && !privileges.increase_quota)
			missing = L"SeIncreaseQuotaPrivilege";

		WCHAR message[512];
		_snwprintf_s(
			message,
			ARRAYSIZE(message),
			_TRUNCATE,
			L"ไม่สามารถเปิดใช้งานสิทธิ์ที่จำเป็นได้: %s\r\n"
			L"กรุณารันโปรแกรมในฐานะ Administrator\r\n",
			missing
		);
		ShowText(APP_NAME L" - สิทธิ์ไม่เพียงพอ", message, MB_ICONERROR, options.quiet);
		return EXIT_CODE_PRIVILEGE_ERROR;
	}

	MEMORY_SNAPSHOT before;
	if (!CaptureMemorySnapshot(&before))
	{
		WCHAR message[256];
		_snwprintf_s(
			message,
			ARRAYSIZE(message),
			_TRUNCATE,
			L"ไม่สามารถอ่านสถานะหน่วยความจำก่อนล้างได้ (Win32 error %lu)\r\n",
			GetLastError()
		);
		ShowText(APP_NAME, message, MB_ICONERROR, options.quiet);
		return EXIT_CODE_RUNTIME_ERROR;
	}

	ULONGLONG start_tick = GetTickCount64();
	STEP_RESULT results[CLEAN_STEP_COUNT];
	RunAllCleanSteps(results, &os);
	ULONG64 elapsed_ms = (ULONG64)(GetTickCount64() - start_tick);

	MEMORY_SNAPSHOT after;
	if (!CaptureMemorySnapshot(&after))
		after = before;

	size_t ok_count = 0;
	size_t skipped_count = 0;
	size_t failed_count = 0;
	for (size_t i = 0; i < CLEAN_STEP_COUNT; i++)
	{
		switch (results[i].state)
		{
			case STEP_STATE_OK:
				ok_count++;
				break;
			case STEP_STATE_SKIPPED:
				skipped_count++;
				break;
			case STEP_STATE_FAILED:
			default:
				failed_count++;
				break;
		}
	}

	ULONG64 freed_bytes = (after.used_bytes < before.used_bytes)
		? (before.used_bytes - after.used_bytes)
		: 0;

	WCHAR str_freed[64];
	WCHAR str_total[64];
	WCHAR str_available[64];
	FormatBytes(freed_bytes, str_freed, ARRAYSIZE(str_freed));
	FormatBytes(after.status.ullTotalPhys, str_total, ARRAYSIZE(str_total));
	FormatBytes(after.status.ullAvailPhys, str_available, ARRAYSIZE(str_available));

	DWORD before_load = before.status.dwMemoryLoad;
	DWORD after_load = after.status.dwMemoryLoad;
	LONG load_diff = (LONG)before_load - (LONG)after_load;

	WCHAR load_change[64];
	if (load_diff > 0)
		_snwprintf_s(load_change, ARRAYSIZE(load_change), _TRUNCATE, L"-%ld%%", load_diff);
	else if (load_diff < 0)
		_snwprintf_s(load_change, ARRAYSIZE(load_change), _TRUNCATE, L"+%ld%%", -load_diff);
	else
		wcsncpy_s(load_change, ARRAYSIZE(load_change), L"ไม่เปลี่ยนแปลง", _TRUNCATE);

	PrintConsole(L"\r\n================================================================\r\n");
	PrintConsole(L"  %s v%s - ล้างหน่วยความจำระบบ\r\n", APP_NAME, APP_VERSION);
	PrintConsole(L"================================================================\r\n");
	PrintConsole(L"  ระบบปฏิบัติการ : %s (%lu.%lu.%lu)\r\n", OsDisplayName(&os), os.major, os.minor, os.build);
	PrintConsole(L"  สิทธิ์         : Administrator\r\n\r\n");
	PrintConsole(L"  ขั้นตอนการทำงาน:\r\n");

	for (size_t i = 0; i < CLEAN_STEP_COUNT; i++)
	{
		WCHAR outcome[160];
		FormatStepOutcome(&results[i], outcome, ARRAYSIZE(outcome));
		PrintConsole(
			L"    [%u/%u] %-28s : %s (%I64u ms)\r\n",
			(unsigned)(i + 1),
			(unsigned)CLEAN_STEP_COUNT,
			results[i].name,
			outcome,
			results[i].elapsed_ms
		);
	}

	PrintConsole(L"\r\n");
	PrintConsole(
		L"  สรุป: สำเร็จ %u, ข้าม %u, ล้มเหลว %u (จากทั้งหมด %u ขั้นตอน)\r\n",
		(unsigned)ok_count,
		(unsigned)skipped_count,
		(unsigned)failed_count,
		(unsigned)CLEAN_STEP_COUNT
	);
	PrintConsole(L"  คืนหน่วยความจำได้ : %s\r\n", str_freed);
	PrintConsole(L"  หน่วยความจำว่าง  : %s จาก %s\r\n", str_available, str_total);
	PrintConsole(
		L"  การใช้งาน RAM    : %lu%% -> %lu%% (%s)\r\n",
		before_load,
		after_load,
		load_change
	);
	PrintConsole(L"  เวลารวม          : %I64u ms\r\n\r\n", elapsed_ms);

	if (failed_count == 0)
	{
		PrintConsole(L"  สถานะ: ล้างหน่วยความจำสำเร็จเรียบร้อยแล้ว!\r\n");
	}
	else
	{
		PrintConsole(
			L"  สถานะ: ล้างหน่วยความจำสำเร็จบางส่วน (มี %u ขั้นตอนที่ล้มเหลว)\r\n",
			(unsigned)failed_count
		);
	}
	PrintConsole(L"================================================================\r\n\r\n");

	if (!options.quiet)
	{
		WCHAR notification_title[64];
		WCHAR notification_body[512];
		DWORD info_flags;

		if (failed_count == 0)
		{
			wcsncpy_s(notification_title, ARRAYSIZE(notification_title), APP_NAME, _TRUNCATE);
			_snwprintf_s(
				notification_body,
				ARRAYSIZE(notification_body),
				_TRUNCATE,
				L"คืนหน่วยความจำแล้ว %s\r\nหน่วยความจำว่าง %s จาก %s (ใช้ %lu%%)",
				str_freed,
				str_available,
				str_total,
				after_load
			);
			info_flags = NIIF_INFO;
		}
		else
		{
			wcsncpy_s(notification_title, ARRAYSIZE(notification_title), APP_NAME L" - สำเร็จบางส่วน", _TRUNCATE);
			_snwprintf_s(
				notification_body,
				ARRAYSIZE(notification_body),
				_TRUNCATE,
				L"ล้างไม่สำเร็จ %u จาก %u ขั้นตอน\r\nคืนหน่วยความจำได้ %s, ว่าง %s",
				(unsigned)failed_count,
				(unsigned)CLEAN_STEP_COUNT,
				str_freed,
				str_available
			);
			info_flags = NIIF_WARNING;
		}

		BOOL shown = ShowTrayBalloonNotification(notification_title, notification_body, info_flags);
		if (!shown && !ConsoleIsAvailable() && IsInteractiveDesktop())
		{
			MessageBoxW(
				NULL,
				notification_body,
				notification_title,
				MB_OK | ((failed_count == 0) ? MB_ICONINFORMATION : MB_ICONWARNING) | MB_SETFOREGROUND
			);
		}
	}

	return (failed_count == 0) ? EXIT_CODE_OK : EXIT_CODE_PARTIAL_FAILURE;
}
