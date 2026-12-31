# Rounded Setup 1.2.0 compatibility

Local checks on 29 December 2026 used a temporary home and private Wayland sessions. The package builds carry source. Each user compiles the effect locally to match the installed KWin.

| Environment | KWin | Qt | What passed |
| --- | --- | --- | --- |
| Arch Linux, x86-64 | 6.8.4 | 6.12.1 | Native build, settings panel, preview pixels, package extraction and virtual Wayland checks |
| Fedora 45, x86-64 | 6.8.4 | 6.12.1 | RPM content check and DNF dependency resolution |
| Ubuntu 26.04, amd64 | 6.6.7 | 6.10.2 | DEB content check and APT dependency resolution |

The Fedora and Ubuntu checks used clean containers and package manager dry runs. Native builds and desktop behavior on those distributions still need verification. The Ubuntu version above predates the KWin 6.8 preview integration.

## Arch test results

| Check | 100% | 125% | 150% | 175% | 200% |
| --- | --- | --- | --- | --- | --- |
| Settings dialog, expanded and compact views | Pass | Pass | Pass | Pass | Pass |
| Overview and Present Windows, current and all desktops | Pass | Pass | Pass | Pass | Pass |
| Near-native stripe contrast and live content updates | Pass | Pass | Pass | Pass | Pass |
| Fullscreen edges and square app rules | Pass | Pass | Pass | Pass | Pass |
| Kitty blur boundaries, square rule, restore and unload | Pass | Pass | Pass | Pass | Pass |

At 100%, the Kitty test also verifies palette outline color, width and tile override removal. Tests used isolated displays. Real multi-monitor hardware, the optional notification applet and other GPU drivers remain separate checks.

## Preview stability during capture

On 1 January 2027, the [capture test](development.md#test-preview-stability-during-capture) passed on Arch with KWin 6.8.4 and Qt 6.12.1. It ran 24 open and close cycles across two virtual outputs at 100% scale. Both preview masks appeared in every cycle. KWin clipped underlying window draws only in the 12 cycles with **Skip windows hidden behind previews** enabled.

The final run checked 31 snapshots, 1,161 recorded frames and 300 frames from a second local PipeWire reader. The expected windows stayed visible and the moving stripe passed the half-second motion check. The longest interval between recorded frames was 100 ms, so shorter flicker could go undetected. Portal-based screen sharing and physical multi-monitor setups remain unverified.

## Plasma-only blur

On Arch with KWin 6.8.4, the virtual Wayland pixel test passed at 100%, 125%, 150%, 175% and 200%. It used a real Kitty window requesting blur and test surfaces with Plasma panel, applet popup and notification roles. Only pixels inside the requested Plasma masks blurred. At 100% the test also toggled the filter off and back on with the surfaces open. GPU timings remain unmeasured.

## Feature boundaries

- Use Wayland for the bundled plugin. The Plasma style can be installed separately.
- Rounded Overview and Present Windows previews require KWin 6.8 or later on Wayland with Qt Shader Tools at build time. The native fractional-scale renderer and circular blur clipping are currently compiled for KWin 6.8 releases below 6.8.80.
- After a KWin update, run the dependency check, rebuild, and sign out and back in. Use the [diagnostic report](setup.md#troubleshooting) to check what the running plugin supports.

[Reproduce the checks](development.md) · [Install or remove](setup.md#distribution-packages)
