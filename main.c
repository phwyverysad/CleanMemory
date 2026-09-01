#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <winternl.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "ntdll.lib")

//
// NT Definitions & Structures
//
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#define SystemFileCacheInformationEx ((SYSTEM_INFORMATION_CLASS)21)
#define SystemMemoryListInformation ((SYSTEM_INFORMATION_CLASS)80)
#define SystemRegistryReconciliationInformation ((SYSTEM_INFORMATION_CLASS)124)
#define SystemCombinePhysicalMemoryInformation ((SYSTEM_INFORMATION_CLASS)130)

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
	ULONG_PTR PagesCombined;
	ULONG Flags;
} MEMORY_COMBINE_INFORMATION_EX, *PMEMORY_COMBINE_INFORMATION_EX;

#define MOUNTMGR_DEVICE_NAME L"\\Device\\MountPointManager"
#define IOCTL_MOUNTMGR_QUERY_POINTS 0x006D0008

typedef struct _MOUNTMGR_MOUNT_POINT
{
	ULONG SymbolicLinkNameOffset;
	USHORT SymbolicLinkNameLength;
	USHORT UniqueIdOffset;
	USHORT UniqueIdLength;
	ULONG DeviceNameOffset;
	USHORT DeviceNameLength;
} MOUNTMGR_MOUNT_POINT, *PMOUNTMGR_MOUNT_POINT;

typedef struct _MOUNTMGR_MOUNT_POINTS
{
	ULONG Size;
	ULONG NumberOfMountPoints;
	MOUNTMGR_MOUNT_POINT MountPoints[1];
} MOUNTMGR_MOUNT_POINTS, *PMOUNTMGR_MOUNT_POINTS;

#define MOUNTMGR_IS_VOLUME_NAME(s) \
	((s)->Length >= 96 && (s)->Buffer[0] == L'\\' && (s)->Buffer[1] == L'?' && (s)->Buffer[2] == L'?' && (s)->Buffer[3] == L'\\' && (s)->Buffer[4] == L'V' && (s)->Buffer[5] == L'o' && (s)->Buffer[6] == L'l' && (s)->Buffer[7] == L'u' && (s)->Buffer[8] == L'm' && (s)->Buffer[9] == L'e')

//
// NTDLL Function Prototypes
//
typedef NTSTATUS (NTAPI *PFN_NtSetSystemInformation)(
	_In_ SYSTEM_INFORMATION_CLASS SystemInformationClass,
	_In_reads_bytes_opt_(SystemInformationLength) PVOID SystemInformation,
	_In_ ULONG SystemInformationLength
);

typedef NTSTATUS (NTAPI *PFN_RtlAdjustPrivilege)(
	_In_ ULONG Privilege,
	_In_ BOOLEAN Enable,
	_In_ BOOLEAN CurrentThread,
	_Out_ PBOOLEAN Enabled
);

//
// Format Byte Size
//
VOID FormatBytes (ULONG64 bytes, LPWSTR buffer, DWORD buffer_len)
{
	if (bytes >= (1024ULL * 1024ULL * 1024ULL))
	{
		double gb = (double)bytes / (1024.0 * 1024.0 * 1024.0);
		_snwprintf_s (buffer, buffer_len, _TRUNCATE, L"%.2f GB", gb);
	}
	else if (bytes >= (1024ULL * 1024ULL))
	{
		double mb = (double)bytes / (1024.0 * 1024.0);
		_snwprintf_s (buffer, buffer_len, _TRUNCATE, L"%.2f MB", mb);
	}
	else if (bytes >= 1024ULL)
	{
		double kb = (double)bytes / 1024.0;
		_snwprintf_s (buffer, buffer_len, _TRUNCATE, L"%.2f KB", kb);
	}
	else
	{
		_snwprintf_s (buffer, buffer_len, _TRUNCATE, L"%I64u B", bytes);
	}
}

//
// Console Support
//
static BOOLEAN g_has_console = FALSE;

VOID InitConsoleOutput ()
{
	HANDLE hstdout = GetStdHandle (STD_OUTPUT_HANDLE);
	if (hstdout && hstdout != INVALID_HANDLE_VALUE)
	{
		DWORD type = GetFileType (hstdout);
		if (type == FILE_TYPE_CHAR || type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE)
		{
			g_has_console = TRUE;
			return;
		}
	}

	if (AttachConsole (ATTACH_PARENT_PROCESS))
	{
		g_has_console = TRUE;
	}
}

VOID PrintConsole (LPCWSTR format, ...)
{
	InitConsoleOutput ();

	HANDLE hstdout = GetStdHandle (STD_OUTPUT_HANDLE);
	if (!hstdout || hstdout == INVALID_HANDLE_VALUE)
		return;

	WCHAR buffer[2048];
	va_list args;
	va_start (args, format);
	_vsnwprintf_s (buffer, ARRAYSIZE (buffer), _TRUNCATE, format, args);
	va_end (args);

	DWORD mode;
	if (GetConsoleMode (hstdout, &mode))
	{
		DWORD written;
		WriteConsoleW (hstdout, buffer, (DWORD)wcslen (buffer), &written, NULL);
	}
	else
	{
		CHAR utf8[4096];
		INT bytes = WideCharToMultiByte (CP_UTF8, 0, buffer, -1, utf8, sizeof (utf8), NULL, NULL);
		if (bytes > 1)
		{
			DWORD written;
			WriteFile (hstdout, utf8, (DWORD)(bytes - 1), &written, NULL);
		}
	}
}

//
// Enable System Privileges
//
BOOLEAN EnablePrivileges ()
{
	HMODULE hntdll = GetModuleHandleW (L"ntdll.dll");
	if (hntdll)
	{
		PFN_RtlAdjustPrivilege pRtlAdjustPrivilege = (PFN_RtlAdjustPrivilege)GetProcAddress (hntdll, "RtlAdjustPrivilege");
		if (pRtlAdjustPrivilege)
		{
			BOOLEAN enabled;
			pRtlAdjustPrivilege (19, TRUE, FALSE, &enabled); // SeIncreaseQuotaPrivilege
			pRtlAdjustPrivilege (20, TRUE, FALSE, &enabled); // SeProfileSingleProcessPrivilege
			pRtlAdjustPrivilege (28, TRUE, FALSE, &enabled); // SeManageVolumePrivilege
			pRtlAdjustPrivilege (20, TRUE, FALSE, &enabled); // SeDebugPrivilege
		}
	}

	HANDLE htoken;
	if (OpenProcessToken (GetCurrentProcess (), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &htoken))
	{
		TOKEN_PRIVILEGES tp;
		LPCWSTR privs[] = {
			SE_INCREASE_QUOTA_NAME,
			SE_PROF_SINGLE_PROCESS_NAME,
			SE_MANAGE_VOLUME_NAME,
			SE_DEBUG_NAME
		};

		tp.PrivilegeCount = 1;
		tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

		for (int i = 0; i < ARRAYSIZE (privs); i++)
		{
			if (LookupPrivilegeValueW (NULL, privs[i], &tp.Privileges[0].Luid))
			{
				AdjustTokenPrivileges (htoken, FALSE, &tp, sizeof (tp), NULL, NULL);
			}
		}

		CloseHandle (htoken);
	}

	return TRUE;
}

//
// Windows Version Check
//
BOOL IsWindows81OrGreater ()
{
	OSVERSIONINFOEXW osvi = { sizeof (osvi), 6, 3, 0, 0, {0}, 0, 0 };
	DWORDLONG mask = VerSetConditionMask (
		VerSetConditionMask (0, VER_MAJORVERSION, VER_GREATER_EQUAL),
		VER_MINORVERSION, VER_GREATER_EQUAL
	);
	return VerifyVersionInfoW (&osvi, VER_MAJORVERSION | VER_MINORVERSION, mask);
}

BOOL IsWindows10OrGreater ()
{
	OSVERSIONINFOEXW osvi = { sizeof (osvi), 10, 0, 0, 0, {0}, 0, 0 };
	DWORDLONG mask = VerSetConditionMask (0, VER_MAJORVERSION, VER_GREATER_EQUAL);
	return VerifyVersionInfoW (&osvi, VER_MAJORVERSION, mask);
}

//
// 1. Working Sets
//
NTSTATUS Clean_WorkingSets (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	SYSTEM_MEMORY_LIST_COMMAND cmd = MemoryEmptyWorkingSets;
	return pNtSetSystemInformation (SystemMemoryListInformation, &cmd, sizeof (cmd));
}

//
// 2. System File Cache
//
NTSTATUS Clean_SystemFileCache (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	SYSTEM_FILECACHE_INFORMATION sfci = {0};
	sfci.MinimumWorkingSet = (SIZE_T)-1;
	sfci.MaximumWorkingSet = (SIZE_T)-1;
	NTSTATUS status = pNtSetSystemInformation (SystemFileCacheInformationEx, &sfci, sizeof (sfci));
	SetSystemFileCacheSize ((SIZE_T)-1, (SIZE_T)-1, 0);
	return status;
}

//
// 3. Modified Page List
//
NTSTATUS Clean_ModifiedPageList (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	SYSTEM_MEMORY_LIST_COMMAND cmd = MemoryFlushModifiedList;
	return pNtSetSystemInformation (SystemMemoryListInformation, &cmd, sizeof (cmd));
}

//
// 4. Standby List
//
NTSTATUS Clean_StandbyList (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	SYSTEM_MEMORY_LIST_COMMAND cmd = MemoryPurgeStandbyList;
	return pNtSetSystemInformation (SystemMemoryListInformation, &cmd, sizeof (cmd));
}

//
// 5. Standby Priority 0
//
NTSTATUS Clean_StandbyPriority0 (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	SYSTEM_MEMORY_LIST_COMMAND cmd = MemoryPurgeLowPriorityStandbyList;
	return pNtSetSystemInformation (SystemMemoryListInformation, &cmd, sizeof (cmd));
}

//
// 6. Modified File Cache (Volume Flush)
//
NTSTATUS Clean_ModifiedFileCache ()
{
	PMOUNTMGR_MOUNT_POINTS object_mountpoints = NULL;
	PMOUNTMGR_MOUNT_POINT mountpoint;
	OBJECT_ATTRIBUTES oa = {0};
	IO_STATUS_BLOCK isb;
	UNICODE_STRING us;
	HANDLE hdevice = NULL, hvolume = NULL;
	NTSTATUS status;

	RtlInitUnicodeString (&us, MOUNTMGR_DEVICE_NAME);
	InitializeObjectAttributes (&oa, &us, OBJ_CASE_INSENSITIVE, NULL, NULL);

	status = NtCreateFile (&hdevice, FILE_READ_ATTRIBUTES | SYNCHRONIZE, &oa, &isb, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_OPEN, FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0);
	if (!NT_SUCCESS (status))
		return status;

	ULONG buffer_size = 4096;
	object_mountpoints = (PMOUNTMGR_MOUNT_POINTS)HeapAlloc (GetProcessHeap (), HEAP_ZERO_MEMORY, buffer_size);
	if (!object_mountpoints)
	{
		NtClose (hdevice);
		return STATUS_NO_MEMORY;
	}

	status = NtDeviceIoControlFile (hdevice, NULL, NULL, NULL, &isb, IOCTL_MOUNTMGR_QUERY_POINTS, NULL, 0, object_mountpoints, buffer_size);
	if (status == ((NTSTATUS)0x80000005L) /* STATUS_BUFFER_OVERFLOW */)
	{
		buffer_size = object_mountpoints->Size;
		HeapFree (GetProcessHeap (), 0, object_mountpoints);
		object_mountpoints = (PMOUNTMGR_MOUNT_POINTS)HeapAlloc (GetProcessHeap (), HEAP_ZERO_MEMORY, buffer_size);
		if (object_mountpoints)
			status = NtDeviceIoControlFile (hdevice, NULL, NULL, NULL, &isb, IOCTL_MOUNTMGR_QUERY_POINTS, NULL, 0, object_mountpoints, buffer_size);
	}

	if (NT_SUCCESS (status) && object_mountpoints)
	{
		for (ULONG i = 0; i < object_mountpoints->NumberOfMountPoints; i++)
		{
			mountpoint = &object_mountpoints->MountPoints[i];
			us.Length = mountpoint->SymbolicLinkNameLength;
			us.MaximumLength = mountpoint->SymbolicLinkNameLength + sizeof (WCHAR);
			us.Buffer = (PWSTR)((PBYTE)object_mountpoints + mountpoint->SymbolicLinkNameOffset);

			if (MOUNTMGR_IS_VOLUME_NAME (&us))
			{
				InitializeObjectAttributes (&oa, &us, OBJ_CASE_INSENSITIVE, NULL, NULL);
				status = NtCreateFile (&hvolume, FILE_WRITE_DATA | SYNCHRONIZE, &oa, &isb, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_OPEN, FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT, NULL, 0);
				if (NT_SUCCESS (status))
				{
					FlushFileBuffers (hvolume);
					NtClose (hvolume);
				}
			}
		}
	}

	if (object_mountpoints)
		HeapFree (GetProcessHeap (), 0, object_mountpoints);

	NtClose (hdevice);
	return STATUS_SUCCESS;
}

//
// 7. Registry Cache (Win8.1+)
//
NTSTATUS Clean_RegistryCache (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	if (IsWindows81OrGreater ())
	{
		return pNtSetSystemInformation (SystemRegistryReconciliationInformation, NULL, 0);
	}
	return STATUS_SUCCESS;
}

//
// 8. Combine Memory Lists (Win10+)
//
NTSTATUS Clean_CombineMemoryLists (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	if (IsWindows10OrGreater ())
	{
		MEMORY_COMBINE_INFORMATION_EX combine_info = {0};
		return pNtSetSystemInformation (SystemCombinePhysicalMemoryInformation, &combine_info, sizeof (combine_info));
	}
	return STATUS_SUCCESS;
}

//
// Execute All 8 Cleaning Operations Together
//
VOID Clean_AllMemory (PFN_NtSetSystemInformation pNtSetSystemInformation)
{
	Clean_WorkingSets (pNtSetSystemInformation);
	Clean_SystemFileCache (pNtSetSystemInformation);
	Clean_ModifiedFileCache ();
	Clean_ModifiedPageList (pNtSetSystemInformation);
	Clean_StandbyList (pNtSetSystemInformation);
	Clean_StandbyPriority0 (pNtSetSystemInformation);
	Clean_RegistryCache (pNtSetSystemInformation);
	Clean_CombineMemoryLists (pNtSetSystemInformation);
}

//
// Bottom-Right Tray Balloon Notification
//
#define WM_TRAYICON_MSG (WM_USER + 100)
static volatile BOOL g_tray_done = FALSE;

LRESULT CALLBACK TrayWndProc (HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uMsg)
	{
		case WM_TIMER:
		case WM_DESTROY:
			g_tray_done = TRUE;
			PostQuitMessage (0);
			return 0;

		case WM_TRAYICON_MSG:
			switch (LOWORD (lParam))
			{
				case NIN_BALLOONTIMEOUT:
				case NIN_BALLOONUSERCLICK:
				case NIN_BALLOONHIDE:
				case WM_LBUTTONDOWN:
				case WM_RBUTTONDOWN:
					g_tray_done = TRUE;
					PostQuitMessage (0);
					return 0;
			}
			break;
	}
	return DefWindowProcW (hwnd, uMsg, wParam, lParam);
}

VOID ShowTrayBalloonNotification (
	LPCWSTR title,
	LPCWSTR message_text
)
{
	WNDCLASSEXW wc = {0};
	wc.cbSize = sizeof (wc);
	wc.lpfnWndProc = TrayWndProc;
	wc.hInstance = GetModuleHandleW (NULL);
	wc.lpszClassName = L"CleanMemoryTrayHost";
	RegisterClassExW (&wc);

	HWND hwnd = CreateWindowExW (
		0, wc.lpszClassName, L"CleanMemory",
		WS_OVERLAPPED, 0, 0, 0, 0,
		NULL, NULL, wc.hInstance, NULL
	);

	if (!hwnd)
		return;

	NOTIFYICONDATAW nid = {0};
	nid.cbSize = sizeof (nid);
	nid.hWnd = hwnd;
	nid.uID = 1001;
	nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_INFO | NIF_REALTIME;
	nid.uCallbackMessage = WM_TRAYICON_MSG;
	nid.hIcon = (HICON)LoadImageW (wc.hInstance, MAKEINTRESOURCEW (100), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED);
	if (!nid.hIcon)
		nid.hIcon = LoadIconW (NULL, IDI_APPLICATION);

	nid.dwInfoFlags = NIIF_INFO | NIIF_LARGE_ICON;
	wcsncpy_s (nid.szTip, ARRAYSIZE (nid.szTip), title, _TRUNCATE);
	wcsncpy_s (nid.szInfoTitle, ARRAYSIZE (nid.szInfoTitle), title, _TRUNCATE);
	wcsncpy_s (nid.szInfo, ARRAYSIZE (nid.szInfo), message_text, _TRUNCATE);

	Shell_NotifyIconW (NIM_ADD, &nid);
	nid.uVersion = NOTIFYICON_VERSION_4;
	Shell_NotifyIconW (NIM_SETVERSION, &nid);

	// Modify to show balloon
	Shell_NotifyIconW (NIM_MODIFY, &nid);

	// Keep alive for 3.5 seconds to display balloon smoothly
	SetTimer (hwnd, 1, 3500, NULL);

	MSG msg;
	while (!g_tray_done && GetMessageW (&msg, NULL, 0, 0))
	{
		TranslateMessage (&msg);
		DispatchMessageW (&msg);
	}

	Shell_NotifyIconW (NIM_DELETE, &nid);
	DestroyWindow (hwnd);
	UnregisterClassW (wc.lpszClassName, wc.hInstance);
}

//
// Main Entry Point
//
int APIENTRY wWinMain (
	HINSTANCE hInstance,
	HINSTANCE hPrevInstance,
	LPWSTR lpCmdLine,
	int nShowCmd
)
{
	InitCommonControls ();
	InitConsoleOutput ();

	BOOLEAN is_quiet = FALSE;
	if (wcsstr (lpCmdLine, L"-silent") || wcsstr (lpCmdLine, L"/silent") ||
		wcsstr (lpCmdLine, L"-quiet") || wcsstr (lpCmdLine, L"/quiet") ||
		wcsstr (lpCmdLine, L"-q") || wcsstr (lpCmdLine, L"/q"))
	{
		is_quiet = TRUE;
	}

	HMODULE hntdll = GetModuleHandleW (L"ntdll.dll");
	if (!hntdll)
	{
		PrintConsole (L"[ERROR] Failed to load ntdll.dll!\r\n");
		return 1;
	}

	PFN_NtSetSystemInformation pNtSetSystemInformation =
		(PFN_NtSetSystemInformation)GetProcAddress (hntdll, "NtSetSystemInformation");

	if (!pNtSetSystemInformation)
	{
		PrintConsole (L"[ERROR] NtSetSystemInformation not found!\r\n");
		return 1;
	}

	EnablePrivileges ();

	// 1. Snapshot Before Cleaning
	MEMORYSTATUSEX mem_before = { sizeof (mem_before) };
	GlobalMemoryStatusEx (&mem_before);

	ULONG64 before_used = mem_before.ullTotalPhys - mem_before.ullAvailPhys;
	DWORD before_load = mem_before.dwMemoryLoad;

	DWORD start_tick = GetTickCount ();

	// 2. Perform Immediate Cleaning of ALL 8 Memory Regions
	Clean_AllMemory (pNtSetSystemInformation);

	DWORD elapsed_ms = GetTickCount () - start_tick;

	// 3. Snapshot After Cleaning
	MEMORYSTATUSEX mem_after = { sizeof (mem_after) };
	GlobalMemoryStatusEx (&mem_after);

	ULONG64 after_used = mem_after.ullTotalPhys - mem_after.ullAvailPhys;
	DWORD after_load = mem_after.dwMemoryLoad;

	ULONG64 freed_bytes = (after_used < before_used) ? (before_used - after_used) : 0;
	LONG load_diff = (LONG)before_load - (LONG)after_load;

	WCHAR str_freed[64], str_total[64], str_avail[64], str_used_before[64], str_used_after[64];
	FormatBytes (freed_bytes, str_freed, ARRAYSIZE (str_freed));
	FormatBytes (mem_after.ullTotalPhys, str_total, ARRAYSIZE (str_total));
	FormatBytes (mem_after.ullAvailPhys, str_avail, ARRAYSIZE (str_avail));
	FormatBytes (before_used, str_used_before, ARRAYSIZE (str_used_before));
	FormatBytes (after_used, str_used_after, ARRAYSIZE (str_used_after));

	// 4. Print Summary to Console
	PrintConsole (
		L"\r\n========================================================\r\n"
		L"  Clean Memory - ล้างหน่วยความจำทั้งหมด\r\n"
		L"========================================================\r\n\r\n"
		L"  ล้างหน่วยความจำแล้ว:        %s\r\n"
		L"  จำนวนหน่วยความจำที่ใช้ได้:   %s (จากทั้งหมด %s)\r\n"
		L"  การใช้งาน RAM:             %lu%% ➔ %lu%% (%s%ld%%)\r\n"
		L"  เวลาที่ใช้:                %lu ms\r\n\r\n"
		L"  สถานะ: ล้างหน่วยความจำสำเร็จเรียบร้อยแล้ว!\r\n"
		L"========================================================\r\n\r\n",
		str_freed,
		str_avail, str_total,
		before_load, after_load, (load_diff >= 0 ? L"-" : L"+"), abs (load_diff),
		elapsed_ms
	);

	// 5. Show Bottom-Right Notification (Clean Memory)
	if (!is_quiet)
	{
		WCHAR notification_body[512];
		_snwprintf_s (
			notification_body,
			ARRAYSIZE (notification_body),
			_TRUNCATE,
			L"ล้างหน่วยความจำแล้ว %s\r\nจำนวนหน่วยความจำที่ใช้ได้ %s",
			str_freed,
			str_avail
		);

		ShowTrayBalloonNotification (
			L"Clean Memory",
			notification_body
		);
	}

	return 0;
}
