# Development

The root `install.sh` is the entry point for users. The scripts it calls keep build steps, settings changes and rollback separate.

| Directory | Contents |
| --- | --- |
| `assets/` | Plasma fallback frames and JSON presets |
| `vendor/KDE-Rounded-Corners/src/` | KWin effect, shaders and native settings in `kcm/` |
| `notifications/` | Optional applet build and ordered Plasma Workspace patches |
| `scripts/` | Build helpers, installation, state management, live updates and packaging |
| `tests/` | Isolated installer tests and native rendering and interaction tests |

## Validate

Run from the repository root. The lifecycle test creates a temporary home and simulates Plasma, KWin and systemd. It uses the installed KDE config tools when available. Add `--mock-config` to exercise the fallback used in CI.

```bash
python3 scripts/check-theme.py --assets-only
python3 tests/test-presets.py
python3 tests/test-install.py
QT_QPA_PLATFORM=offscreen bash scripts/build-effect.sh --test
```

The native suite requires the full development environment. For extra SVG pixel checks, install PySide6 and run `python3 tests/test-presets.py --render`. The optional applet tests are described in [test-notifications.py](../tests/test-notifications.py). The [validation workflow](https://github.com/Kanishkchahar/kde-rounded-setup/blob/main/.github/workflows/validate.yml) also checks rendered shader output using EGL and OpenGL ES.

## Package

```bash
bash scripts/package.sh
```

This writes `~/.cache/kde-rounded-setup/kde-rounded-setup.tar.gz` or accepts an output path as the first argument. The archive includes the working sources, tests, documentation and licenses. It excludes Git metadata, Python caches and local build directories. Extract it on the target computer and use the same [installation steps](../README.md#install).

For a distribution build, `bash scripts/build-effect.sh --prefix /usr` configures and builds without installing. Stage the CMake installation under a packaging directory with `DESTDIR`. The user installer is independent of that system packaging path.
