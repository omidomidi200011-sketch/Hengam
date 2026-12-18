# Hengam (هنگام)

Windows 11 taskbar date popover with Jalali, Gregorian and Hijri dates, plus the day's occasions from time.ir.

## Build

    xmake f -m release -a x64
    xmake
    xmake run hengam

Debug:

    xmake f -m debug && xmake

## Installer

    xmake f -m release -a x64
    xmake build setup
    build\windows\x64\release\setup.exe

## Notes

- Requires Windows 11, Visual Studio 2022 Build Tools (MSVC and Windows SDK) and xmake. See BUILD.md.
- The setup target appends `hengam.exe` to `setup.exe`, followed by the nine bytes `HENGAMPG1` and the payload length.

## Assets to replace

| File | State | Replace with |
| --- | --- | --- |
| `resources/app.ico` | Placeholder | Your icon, multi-size ICO, same name |
| `resources/hengam.png` | Placeholder, shown on the installer splash | Square PNG, ideally 256×256, same name |
| `resources/vazirmatn-ui-regular.ttf` | **Not included** | A licensed (SIL OFL) Vazirmatn UI or Vazirmatn Regular TTF, renamed to this |

The build succeeds without the TTF. The cards then use an installed "Vazirmatn UI" or "Vazirmatn" font, and Segoe UI if neither is installed. After adding the TTF, run `xmake f -c` with your usual mode and arch, then `xmake -r`, so it gets embedded.

## Behavior and verification

Exit a running copy before installing. Setup writes to %LOCALAPPDATA%\Programs\Hengam, creates a per-user shortcut, enables Start with Windows and starts the app. Right-click the tray icon to disable startup or exit. The unsigned installer ends with the active configuration's executable, nine ASCII bytes HENGAMPG1 and an eight-byte little-endian payload length. Signing the combined file would change its trailer.

Hover over the clock or click the tray icon. Check the three calendars and move into the card to open About. Click outside either card. Repeat on each display, including at a different scale. Check the tray after restarting Explorer. On builds without a distinct clock control the rightmost 120 logical pixels are used.

The worker requests https://www.time.ir/today and stores only matching local dates in %LOCALAPPDATA%\Hengam\today.json. Try launching with and without a network connection. With no current cache the card can take up to 1.2 seconds to appear. Local Hijri dates use a tabular approximation. Friday is marked locally. Other holiday and occasion information requires current data. Site markup changes may require a parser update.
