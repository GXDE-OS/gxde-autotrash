# GXDE AutoTrash

A small GXDE utility to configure automatic cleanup of the trash. The interface
is built with Qt 6 and [DTK2Widget]; the actual deletion is delegated to the
`autotrash` command and scheduled with `gxde-k9`.

This replaces the old `zenity`/`garma` dialogs with a native settings window.

| Light | Dark |
| --- | --- |
| ![Autotrash Manager, light theme](docs/screenshot.png) | ![Autotrash Manager, dark theme](docs/screenshot-dark.png) |

## Features

- Enable or disable automatic cleanup (gxde-k9 timer and login autostart).
- Choose how many days files stay in the trash (1–3650 days).
- Clean the trash immediately, with a desktop notification when it finishes.
- Chinese translation shipped with Qt Linguist.
- Headless `--cleanup` mode used by the timer and the autostart entry.

## Build

On GXDE 25.4 or a compatible Debian-based system:

```bash
sudo apt install build-essential cmake pkg-config debhelper \
    qt6-base-dev qt6-tools-dev qt6-l10n-tools \
    libdtk6core-dev libdtk2widget6-dev

cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build
sudo cmake --install build
```

To build the Debian package directly, use the helper script:

```bash
./build-deb -d
```

The resulting `.deb` is written to the parent directory.

## Usage

```bash
gxde-autotrash            # open the settings window
gxde-autotrash --cleanup  # clean the trash using the saved retention period
gxde-autotrash --help
```

`--cleanup` is what the gxde-k9 timer and the login autostart entry run, so it
never shows a window or a notification.

## Files

The application manages these files:

| File | Purpose |
| --- | --- |
| `~/.config/GXDE/gxde-autotrash/autotrash_manager.conf` | Retention period (`CLEANUP_DAYS`) |
| `~/.local/share/GXDE/gxde-k9/timer/autotrash.timer` | gxde-k9 schedule (runs every 6 hours) |
| `~/.config/autostart/autotrash.desktop` | Cleanup at login |

Timer entries created by gxde-autotrash 1.x are migrated to the current format
when the window is opened. Custom schedules are left untouched.

## Translations

The source strings are in English; the Chinese catalog lives in
`translations/gxde-autotrash_zh_CN.ts`. After changing strings, update and
compile it with:

```bash
cmake --build build --target update_translations
cmake --build build
```

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).

[DTK2Widget]: https://gitee.com/GXDE-OS/dtk2widget-qt6
