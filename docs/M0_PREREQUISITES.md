# M0 prerequisite audit

**Date:** 10 December 2026  
**Owner:** technical-director  
**Project:** The Names We Keep, an unofficial fan concept not affiliated with Rockstar Games  
**Status:** Preflight only. No M0 story is ready or accepted, and no engine performance budget has been measured.

Git with LFS and the owner's current laptop are confirmed. Unreal Engine 5.8.4 and Visual Studio 2022 with all five game development components are installed. Unreal AutomationTool verified the Win64 SDK, and UnrealBuildTool compiled and linked a temporary editor module.

## Inventory snapshot 10 December 2026

This table records the initial inventory. The installation update below records the versions now in use.

| Item | Observed version or configuration | M0 assessment |
| --- | --- | --- |
| Reference laptop | Dell Latitude 5540, Core i7-1370P, Intel Iris Xe | Matches D-CH-17. |
| Memory | 31.66 GiB usable; two 16 GB modules reported at 5200 MT/s | Reference configuration recorded. |
| OS and display | Windows 11 Pro build 26200; 1920 × 1080 at 60 Hz | Reference display configuration recorded. |
| Power | AC connected; battery at 100% during inventory | A future run must record power again and complete its warm-up. |
| Storage | C: 953.0 GB total, 259.9 GB free during inventory | Recheck after engine installation, downloads, and derived-data growth. |
| Intel graphics driver | Signed Intel 32.0.101.7077; package date 2025-09-16 | Installed baseline only; not yet qualified or adopted as the minimum driver. No demonstrated mandatory upgrade. |
| Visual Studio | Community 2022 17.14.19; installation version 17.14.36623.8 | Meets Epic's documented VS 2022 version floor for UE 5.8. |
| MSVC | Tool folder 14.44.35207; compiler 19.44.35219, product version 14.44.35219 | Compiler executable version recorded separately from its folder name. |
| Windows SDK | Headers 10.0.26100.0; servicing package 10.1.26100.6584 | Meets Epic's recommended SDK family. |
| .NET SDKs | 8.0.413 and 9.0.306 | Retain; check Unreal's bundled SDK after installation. |
| VS workloads and tools | Desktop C++, .NET desktop, MAUI, AddressSanitizer, C++ profiling tools | Already present. |
| Git and LFS | Git 2.51.0.windows.1; Git LFS 3.7.0 | Local repository initialized on `us-eng-01-bootstrap`; local LFS enabled, ignore rules and attributes verified. No staging, commits, or remotes created. |
| Node | 24.11.1 | World-state tests and validator run successfully. |
| Windows performance tools | WPR/XPerf SDK 10.0.26100.6584; WPA 11.7.383.39833 | Installed; no project capture performed. |
| PresentMon | Portable 2.6.1 | Installed and launch-checked; details below. |
| Epic Games Launcher | 0.132 preview | Launcher installed but signed out; this is not an engine version. |
| Unreal Engine | No engine found in inspected standard directories, registrations, or launcher manifests | Required engine installation remains missing. |
| Session permissions | Not administrator | Installers or ETW collection may need the owner's Windows approval. |

The temporary native test compiled, linked, and ran Win64 C++ using `windows.h` and `GetSystemMetrics` with `/W4 /WX`, with zero warnings. This establishes basic compiler, linker, and SDK functionality. It is not an Unreal compilation, packaged build, or acceptance result.

PresentMon was obtained from the [official Intel-maintained releases](https://github.com/GameTechDev/PresentMon/releases). Its release digest matched SHA-256 `809c339627136cb618b1c702a330045614d90bed42a9a4c74f0d817d8142845a`, and Authenticode reported a valid Intel signature. The installed executable is:

`C:\Users\jesse.russell\AppData\Local\TheNamesWeKeep\Tools\PresentMon\2.6.1\PresentMon-2.6.1-x64.exe`

Its help command reported 2.6.1 and returned exit code 1. That check proves launch only. ETW capture permissions, data collection, and overhead remain untested.

## Installation update 10 December 2026

The owner completed the engine and Visual Studio installation steps. The earlier legacy Launcher attempt ended with MSI code 1602. Both engine versions are now present, so a Launcher replacement is unnecessary for M0. The first Visual Studio command exited with code 5007 because passive mode required elevation. The elevated retry installed all five components, and the owner updated Visual Studio to 17.14.46.

| Item | Current verified version |
| --- | --- |
| M0 engine | UE 5.8.4, changelist 58902052, branch `++UE5+Release-5.8`, at `%USERPROFILE%\Epic Games\UE_5.8` |
| Additional engine | UE 5.9.0, changelist 61469031, side by side |
| Visual Studio Community 2022 | 17.14.46, all five components present, installer reports no reboot required |
| Additional required Visual Studio components | Desktop development with C++ and .NET Framework 4.6.2 targeting pack present |
| MSVC | 14.44.35230, compiler 19.44.35230 |
| Windows SDK | 10.0.26100.0, reported valid by Unreal AutomationTool Turnkey |
| Unreal bundled .NET SDK | 10.0.203, verified by invoking its executable |
| Signed Intel Iris Xe driver | 32.0.101.7077, pinned for M0 measurements in `HANDOFF.md` |

The temporary Win64 Development Editor build succeeded using MSVC 14.44.35230 and Windows SDK 10.0.26100.0. The smoke target uses `BuildSettingsVersion.V7`, which matches UE 5.8.4. The isolated build used `-NoHotReloadFromIDE` because an editor session had Live Coding active. Build evidence is in `Saved/Prerequisites/ue-5.8.4-toolchain.log`. The smoke build verifies the compiler and linker. M0 performance still requires a packaged project build and reference-laptop measurements.

## Toolchain notes

Retain VS 2022 and the existing MSVC 14.44 family. Epic documents VS 2022 17.14 or later for UE 5.8; an Epic engineer also explicitly recommends MSVC 14.44 with VS 2022 or 14.50 with VS 2026. Check the installed engine's `Engine/Config/Windows/Windows_SDK.json` and UBT output for exact preferred and excluded compiler ranges before pinning. [Epic version compatibility](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine?application_version=5.8), [Epic compiler clarification](https://forums.unrealengine.com/t/ue-5-8-fails-to-compile-with-visual-studio-2026-hash-map-missing-source-fix/2732357/7).

Visual Studio Setup reports all five components installed. The installation configuration is at `C:\Users\jesse.russell\AppData\Local\TheNamesWeKeep\Prerequisites\m0.vsconfig`.

| Component ID | Purpose |
| --- | --- |
| `Microsoft.VisualStudio.Workload.NativeGame` | Game development with C++ workload |
| `Component.Unreal.Ide` | Visual Studio Tools for Unreal Engine |
| `Component.Unreal.Debugger` | Blueprint debugger integration |
| `Microsoft.VisualStudio.Component.Unreal.TestAdapter` | Unreal test discovery and debugging |
| `Microsoft.VisualStudio.Component.HLSL` | Shader editing support |

Microsoft places Unreal integration under Game development with C++. HLSL tools support shader work. [Microsoft installation guide](https://learn.microsoft.com/en-us/visualstudio/gamedev/unreal/get-started/vs-tools-unreal-install).

**UE 5.8.4 is the installed M0 candidate in the approved 5.8.x engine family.** Epic released it on 20 October 2026. [Epic 5.8.4 release](https://forums.unrealengine.com/t/5-8-4-hotfix-released/2842775).

Do not add global .NET 10 or replace VS 2022 merely because a newer version is recommended. Epic support states that UE 5.8 bundles its required .NET SDK under `Engine/ThirdParty/DotNet/10.0/win-x64`. Validate that copy through Unreal's tools after installation. VS 2022's inability to build arbitrary .NET 10 C# projects directly in the IDE is a separate workflow limitation to investigate if encountered. [Epic bundled-SDK discussion](https://forums.unrealengine.com/t/5-8-built-from-source-fails-to-launch-due-to-net-process-stalling/2838533).

## Pending prerequisites and decisions

| Item | Remaining action |
| --- | --- |
| Build machine setup | Apply the toolchain pins in `HANDOFF.md` when provisioning build agents. The reference laptop meets those pins. |
| Graphics benchmark | Measure the packaged build on the pinned 32.0.101.7077 driver. |
| XeSS integration | Plugin 3.1 terms and project integration remain pending; TSR is the planned fallback. Intel's v3.1.0 release explicitly supports UE 5.8. [Intel plugin release](https://github.com/GameTechDev/XeSSUnrealPlugin/releases/tag/v3.1.0) |
| CI and storage | CI server, build storage, repository hosting/remote, and unattended nightly access are not established. The existing laptop is the approved run machine for now. |
| High reference PC | Hardware has not been selected; High comparison criteria cannot be accepted without it. |
| Other product decisions | Steam/input route, the Lowest hardware floor, HDR, and other handoff questions remain open. They do not block this inventory; dependent implementation and acceptance must wait for answers. |

Wwise remains proposed and is not an installation prerequisite for this preflight. Photosensitivity analyser access is required before its M3 certification work. Neither is silently selected here.

## Technical review risks

**XeSS mode wording needs review.** US-ENG-03 equates XeSS Quality with 1280 × 720 input and 1920 × 1080 output. Intel's modern SDK guide lists Quality as 1.7× and Ultra Quality as 1.5×. Preserve the agreed resolution target, query actual supported input dimensions, and resolve the label through the owning department and technical review. Do not silently alter the rendering target. [Intel XeSS SR guide](https://github.com/intel/xess/blob/main/doc/xess_sr_developer_guide_english.md).

**Readiness and acceptance are distinct.** US-ENG-01 requires evidence from CI and performance tooling delivered in later stories; US-QA-01 depends on US-ENG-03. Producer, technical-director, and qa-performance must reconcile the sequencing without changing story IDs or claiming acceptance from tools that do not yet exist.

## Checks completed and next steps

The Node suite passed **58 of 58 tests**. Validation passed for content 0.1.0: **36 required missions, 16 optional missions, 34 facts, 23 flags, and 24 objects with 66 variants**. These are reference-build checks, not C++ parity results.

1. Resolve the remaining owner decisions. Complete the technical and QA readiness reviews for US-ENG-01.
2. Build and package US-ENG-01, then collect evidence after at least 15 minutes plugged in on this laptop. Record the measurements before accepting each performance criterion.

No GPU timing, frame rate, memory budget, thermal stability, or M0 engine-gate result is claimed. This local document has not been published.

