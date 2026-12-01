<div align="center">
  <img src="star_emoji.png" alt="WoofClientFucker" width="84" height="84" />
  <h1>WoofClientFucker</h1>
  <p><strong>Open-Source, Read-Only Windows Screenshare Forensics for Minecraft Java Edition</strong></p>
  <p>C++20 &middot; Win32 / Direct2D &middot; Zero Network Uploads &middot; Offline HTML Report &middot; MIT Licensed</p>
</div>

---

## Quick Run

Choose whichever launch method works best on the machine being checked. Both options run the exact same verified binary, perform read-only checks locally, and open a self-contained HTML report on the Desktop.

> **Naming note:** the checked-in prebuilt artifacts are the original **Star Scanner** files (`StarScanner.exe` and the `scan.ps1` launcher that embeds it) and are kept as-is because they cannot be reproduced here; everything built from this source tree is named **WoofClientFucker**. Running `python scripts/release.py` produces `WoofClientFucker.exe` plus a matching launcher — update the three artifact names below when you publish that build.

### Option 1 — PowerShell One-Liner (Recommended)

Open **Windows PowerShell** and run:

```powershell
irm https://raw.githubusercontent.com/star-scanner/star-scanner/main/scan.ps1 | iex
```

1. Extracts `StarScanner.exe` into `%TEMP%`.
2. Verifies its SHA-256 checksum automatically (`76cbea2856eb07b1a95d96a00e7898037c40c599612fed9ea723941c2edf2224`).
3. Launches the active Minecraft instance selector and opens the Desktop HTML report when finished.
4. Cleans up `%TEMP%` on exit.

### Option 2 — Standalone `.exe` (If PowerShell / CMD Is Disabled)

If PowerShell, `irm`, or CMD is restricted or not working:

- **Direct download:** [Download StarScanner.exe](https://github.com/star-scanner/star-scanner/raw/main/StarScanner.exe) *(or grab it from [Releases](https://github.com/star-scanner/star-scanner/releases/latest))*
- **How to run:** Double-click `StarScanner.exe`, accept the UAC elevation prompt (needed for `javaw.exe` memory inspection, Prefetch, and NTFS USN Journal access), select the running Minecraft instance, and press **Start Scan** (or hit **Enter**).

> Optional manual integrity check:
> ```powershell
> Get-FileHash .\StarScanner.exe -Algorithm SHA256
> ```

---

## What It Checks

- **Active Instance Discovery** — automatically detects running `javaw.exe` / `java.exe` Minecraft sessions, launcher (Vanilla, Fabric, Forge, NeoForge, Dawn, Feather, Lunar, Badlion, Modrinth, Prism), account name, version, PID, PC boot time, and session uptime.
- **Process Memory & Injection Telemetry** — scans active instance memory with a single-pass multi-pattern Aho-Corasick engine (ASCII + both UTF-16LE parities) plus guarded regex; detects unbacked PE manual maps, headerless memory regions, inline detour hooks (`wglSwapBuffers`, `SwapBuffers`, `GetAsyncKeyState`, `SendInput`, `mouse_event`), unloaded modules, and previously loaded `javaw.exe` DLLs with local timestamps.
- **Mod & Bytecode Analyzer** — analyzes every `.jar` in the active mods folder in parallel across CPU cores (up to 8 workers, deterministic output order) for obfuscation anomalies, embedded JNI binaries, post-launch modification, internal ZIP timestamp tampering, and signature matches while whitelisting verified clean mods and clients.
- **NTFS USN Journal Timeline** — inspects deleted, replaced, and renamed `.jar`, `.exe`, and `.dll` files inside the active Minecraft directory and `Downloads` / `Desktop`, displaying exact local timestamps and relative timing against Minecraft startup.
- **Tampering & Bypass Evidence** — surfaces read-only Prefetch attributes, cleared Windows Event Logs (Event IDs `3079`, `1102`, `104`), disabled `eventlog`, or modified `hosts` entries as informational evidence.

---

## Build From Source (Open Source)

WoofClientFucker is completely open source (`scanner/`, `signatures/`, `scripts/`, `tests/`). The internal C++ namespace is still `star`.

### Requirements

- Windows 10 / 11 x64
- Visual Studio 2022 or 2026 C++ Build Tools (MSVC x64, Windows SDK)
- CMake 3.20+
- Python 3.10+

### Compile Release Binary & Run Tests

```powershell
git clone https://github.com/star-scanner/star-scanner.git
cd star-scanner

# Generates encrypted signature blob, compiles Release WoofClientFucker.exe, and builds scan.ps1
python scripts/release.py

# Build and run C++ unit tests
cmake --build build --config Release --target star_tests
.\build\tests\Release\star_tests.exe

# Run clean + positive corpus false-positive check
python scripts/run_corpus.py
```

### Dry-Run Mode (Zero Memory Read / Safe Smoke Test)

```powershell
.\WoofClientFucker.exe --dry-run
```

Reports are written to the Desktop as `WoofClientFucker_Report_<timestamp>.html` with a dark, print-friendly layout.

---

## Repository Layout

| Path | Purpose |
|---|---|
| `scan.ps1` | Self-contained PowerShell launcher embedding the verified `StarScanner.exe` |
| `StarScanner.exe` | Standalone x64 release executable (for Option 2) |
| `scanner/` | C++20 engine, Direct2D/Win32 UI, HTML report generator, and forensic modules |
| `signatures/` | JSON signature rules & allowlists compiled into `signatures_blob.hpp` |
| `scripts/` | Build, signature packing, release automation, and corpus validation scripts |
| `tests/` | C++ unit tests (`test_aho_corasick`, `test_correlator`, `test_mod_analyzer`) |

---

## Release Integrity

| Property | Value |
|---|---|
| File | `StarScanner.exe` |
| Size | `965.0 KB (988,160 bytes)` |
| SHA-256 | `76cbea2856eb07b1a95d96a00e7898037c40c599612fed9ea723941c2edf2224` |

---

## License

Released under the [MIT License](LICENSE).
