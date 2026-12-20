<div align="center">

# CleanMemory

**A portable Windows memory cleaner that clears all 8 kernel memory lists in one click — with per-step diagnostics and a tray notification.**

[![Platform](https://img.shields.io/badge/Platform-Windows%207%20%7C%208%20%7C%208.1%20%7C%2010%20%7C%2011-0078D6?style=flat-square&logo=windows&logoColor=white)](#requirements)
[![Language](https://img.shields.io/badge/Language-C%20(Win32%20%2F%20NTDLL)-00599C?style=flat-square&logo=c&logoColor=white)](#build-from-source)
[![Version](https://img.shields.io/badge/Version-2.0.0-blue?style=flat-square)](https://github.com/phwyverysad/CleanMemory/releases)
[![License](https://img.shields.io/badge/License-MIT-green?style=flat-square)](LICENSE)

[**Download CleanMemory.exe**](https://github.com/phwyverysad/CleanMemory/releases/latest) · [Build from source](#build-from-source) · [Usage](#usage)

</div>

---

## Overview

CleanMemory is a single-file, dependency-free memory cleaner for Windows. It calls Native NT APIs (`NtSetSystemInformation`, `NtQuerySystemInformation`) and Win32 APIs directly to trim working sets, purge standby caches, flush modified pages, reconcile the registry cache, and combine duplicate memory pages.

Every step reports its real outcome (`OK`, `SKIPPED`, or `FAILED`) with the underlying NTSTATUS or Win32 error code and elapsed time. No fake success reporting, no external DLLs, no installer.

## Features

- **All 8 memory lists in one pass** — uses native NT APIs (`NtSetSystemInformation`) and Win32 directly, with no third-party dependencies.
- **Per-step diagnostics** — shows `OK` / `SKIPPED` / `FAILED` with NTSTATUS or Win32 error codes and timing for each step.
- **Privilege verification** — checks for Administrator elevation and explicitly enables `SeProfileSingleProcessPrivilege` and `SeIncreaseQuotaPrivilege`, reporting exactly which privileges are missing.
- **Accurate OS detection** — uses `RtlGetVersion` instead of the manifest-affected `VerifyVersionInfo`, so Windows 8.1 / 10 / 11 are identified correctly.
- **Tray balloon notification** — reports the final result from the notification area, switches to a warning icon for partial success, and falls back to a message box if the balloon fails.
- **Full command-line support** — `-silent`, `-quiet`, `--status`, `--help`, `--version`, and well-defined exit codes for Task Scheduler.
- **Built-in elevation** — embeds a UAC manifest with `requireAdministrator`.
- **Silent mode** — run with `-silent` for unattended background execution.
- **Standalone binary** — tiny, portable, no installation, no runtime dependencies (`/MT` static CRT), x64.
- **Hardened build** — `/W4 /WX` (warnings as errors), Control Flow Guard (`/guard:cf`), CET (`/CETCOMPAT`), ASLR (`/DYNAMICBASE`, `/HIGHENTROPYVA`), and NX (`/NXCOMPAT`).

## What's New in 2.0.0

- **Fixed the Registry Cache step** — `SystemInformationClass` corrected from `124` to `155` (`SystemRegistryReconciliationInformation`), which is the correct value and works on Windows 10/11.
- **Removed the redundant `SetSystemFileCacheSize(-1, -1, 0)` call** — the System File Cache step now uses `NtSetSystemInformation` with `SYSTEM_FILECACHE_INFORMATION` directly.
- **Real per-step results** — previously the tool always reported success even when a step failed. Each step's NTSTATUS / Win32 error is now checked and mapped to a correct exit code.
- **Correct privilege handling** — `AdjustTokenPrivileges` results are now verified instead of unconditionally returning `TRUE`, and missing privileges are reported.
- **OS detection via `RtlGetVersion`** — correctly distinguishes Windows 8.1 / 10 / 11 and prints the OS name in the report.
- **Strict argument parsing** — uses `CommandLineToArgvW` instead of `wcsstr`, so unrelated arguments are never mistaken for `-silent`.
- **Better console output** — handles both real consoles (UTF-16 via `WriteConsoleW`) and redirected output (UTF-8), including attaching to the parent console from a GUI process.
- **Improved tray notification** — single balloon via `NIF_INFO` with `NOTIFYICON_VERSION_4`, fallback timer, and `NIIF_WARNING` for partial success.
- **Smarter `build.bat`** — locates Visual Studio automatically via `vswhere` with edition fallbacks, and works from a regular Command Prompt or an existing Developer Command Prompt.
- **Updated manifest and version resource** — version 2.0.0.0, UTF-8 `activeCodePage`, and clearer file description.

## The 8 Memory Lists

| # | Step | What it does |
|---|------|--------------|
| 1 | **Working Sets** | Trims the working set of every process in the system (`MemoryEmptyWorkingSets`). |
| 2 | **System File Cache** | Flushes and trims the Windows system file cache (`SystemFileCacheInformation`). |
| 3 | **Modified File Cache** | Flushes the file cache of all fixed and removable volumes (`FlushFileBuffers`). |
| 4 | **Modified Page List** | Writes modified pages to disk and flushes the list (`MemoryFlushModifiedList`). |
| 5 | **Standby List** | Purges the entire standby cache (`MemoryPurgeStandbyList`). |
| 6 | **Standby List (Priority 0)** | Purges the low-priority standby cache (`MemoryPurgeLowPriorityStandbyList`). |
| 7 | **Registry Cache** | Reconciles and flushes the registry cache (`SystemRegistryReconciliationInformation`, Windows 8.1+; skipped automatically on unsupported systems). |
| 8 | **Combine Memory Lists** | Combines identical memory pages (`SystemCombinePhysicalMemoryInformation`, Windows 10+). |

> Steps not supported by the running OS are reported as `SKIPPED` and are not treated as failures.

## Usage

### Double-click `CleanMemory.exe`

Runs all steps immediately and shows the result in the console (if attached) and as a tray balloon in the bottom-right corner.

### Command-Line Options

> Because the manifest requests `requireAdministrator`, even `--help`, `--version`, or `--status` may show a UAC prompt before running.

| Option | Description |
|--------|-------------|
| `-silent`, `--silent`, `-quiet`, `--quiet`, `-q`, `/q`, `--no-notify` | Silent mode: suppresses the tray balloon. Console output still appears if a console is attached. |
| `-status`, `--status` | Prints the current memory status and exits without cleaning. |
| `-h`, `-help`, `--help`, `-?`, `/?` | Shows the help text. |
| `-version`, `--version` | Shows the program version. |

### Examples

```cmd
:: Clean memory now with a notification
CleanMemory.exe

:: Silent run (for Task Scheduler)
CleanMemory.exe -silent

:: Show current memory status
CleanMemory.exe --status

:: Show version
CleanMemory.exe --version
```

### Exit Codes

| Code | Meaning |
|-----:|---------|
| `0` | Success — no step failed. |
| `1` | Partial success — at least one step failed. |
| `2` | Insufficient privileges — not running as Administrator, or a required privilege could not be enabled. |
| `3` | Invalid command-line option. |
| `4` | Fatal runtime error (for example, memory status could not be read). |

### Scheduling with Task Scheduler

1. Open **Task Scheduler** and choose **Create Task...**
2. **General** tab: name it (for example, `CleanMemory`) and check **Run with highest privileges** (required because the manifest requests Administrator).
3. **Triggers** tab: set the schedule.
4. **Actions** tab: choose **Start a program**
   - **Program/script:** `C:\path\to\CleanMemory.exe`
   - **Add arguments:** `-silent`
5. Test with **Run** and confirm **Last Run Result** is `0x0` (success).

> **Windows SmartScreen note:** on the first launch you may see a blue SmartScreen prompt because this is an unsigned open-source binary downloaded from GitHub. Click **More info**, then **Run anyway**.

## Requirements

- Windows 7 / 8 / 8.1 / 10 / 11 or Windows Server 2008 R2+ (x64)
- Administrator privileges
- No runtime, no installer, no external DLLs

## Build from Source

Requires **Visual Studio 2022 Build Tools or newer** (Community / Professional / Enterprise also work) with the **Desktop development with C++** workload and the Windows SDK.

```cmd
git clone https://github.com/phwyverysad/CleanMemory.git
cd CleanMemory
build.bat
```

`build.bat` locates the toolchain automatically through `vswhere` and falls back to standard installation paths, so it can run from either a regular Command Prompt or a Developer Command Prompt. The output is a single `CleanMemory.exe` (x64, static CRT, no VC++ Redistributable required).

### Build Flags

| Flag | Purpose |
|------|---------|
| `/MT` | Static C runtime — no redistributable needed |
| `/O2 /GL /Gw` | Speed optimization, whole-program optimization, global data optimization |
| `/W4 /WX` | Strict warnings, treated as errors |
| `/GS /guard:cf` | Stack security checks and Control Flow Guard |
| `/utf-8 /std:c17` | UTF-8 source/execution charset, C17 |
| `/DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /CETCOMPAT` | ASLR, NX, and CET mitigations |
| `/SUBSYSTEM:WINDOWS,6.01` | GUI subsystem targeting Windows 7+ |

## Project Structure

```
CleanMemory/
├── main.c            # Application logic: NT API calls, CLI, console, tray notification
├── resource.rc       # Icon, manifest, and version resource
├── app.manifest      # UAC requireAdministrator, compatibility, UTF-8 code page
├── build.bat         # One-command build script (auto-detects Visual Studio)
├── ram-memory.ico    # Application icon
├── ram-memory.png    # Icon preview
├── LICENSE           # MIT License
└── README.md
```

## License

Released under the [MIT License](LICENSE). Copyright (c) 2026 phwyverysad.
