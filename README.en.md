# ScreenShift

Switch your Windows 11 primary display and audio output with one click. The native x64 app runs from a single executable without Qt or an installer.

[Download for Windows 11 x64](https://github.com/MeaChrome/ScreenShift/releases/latest) · [Deutsche Anleitung](https://github.com/MeaChrome/ScreenShift/blob/main/Anleitung.md)

## Set up your profiles

1. Extract the ZIP and open `ScreenShift.exe`. Turn on both displays and your receiver, if used. Windows needs to detect the screens in **Extend** mode.
2. Click the **gear** to the left of the minimize button to open **Options**. To switch from German, go to **Allgemein → Sprache**, select **English** and click **Save**.
3. Under **Options**, choose a different display for each profile. You can use the same audio output for both profiles or keep the current output. Use the pencil on a card to edit its name and select a monitor or TV icon.
4. Resolution, refresh rate and Windows HDR default to **Keep current**. To select a specific combination, choose the resolution first, then the refresh rate. Saving these preferences does not change the active display.
5. Click a profile card to switch. A green check marks the primary display. The pencil and HDR toggle work independently of the card. **Move windows to primary display** also works without switching profiles.

ScreenShift validates requested modes before applying them. It does not power down displays or automatically revert after a countdown. If one step fails, earlier changes may stay in effect.

## General options

ScreenShift follows the current Windows account’s accent color, taskbar light or dark mode and transparency preference. If Windows and apps use separate modes, ScreenShift follows Windows. Changes under **Settings → Personalization → Colors** apply while the app is running. Contrast themes take precedence. The acrylic effect in the main window and tray menu is tuned to resemble the Start menu. Windows can use a solid fallback color.

Window movement, position memory, pointer centering and audio switching can be configured individually. ScreenShift remembers positions, sizes and maximized states for open windows on the outgoing primary display during the current session. It fits restored windows to the available work area. Closed programs are not relaunched. Exclusive fullscreen games and elevated or special windows may refuse to move.

The main window can be centered or anchored at the bottom right with a 20 logical pixel gap from the work area, including the taskbar. At 150% scaling the gap is 30 physical pixels. Starting with Windows and starting minimized are separate options, both off by default.

Closing or minimizing the window sends the app to the system tray when available. Left-click the tray icon to reopen. Right-click for profile switching or **Close** with the red X to exit.

## Hardware and settings

Windows provides the HDR state and active display modes. The main view rounds refresh rates to whole Hz. NVIDIA uses the driver's display VRR mode. AMD uses the FreeSync gaming setting and has been tested with simulated driver responses only. Gray indicates unknown status. These indicators do not measure in-game behavior.

Windows retains each audio endpoint's channel format. The manual stereo and 5.1 controls request PCM with the current bit depth and sample rate using the undocumented IPolicyConfig interface. Driver support varies. The sliders icon opens Windows Sound.

Settings are local to the current Windows user under `HKCU\Software\MonitorTVSwitcher\MonitorTVSwitcher` in `screenShiftProfiles`. Existing native profiles are read on first use. New PCs start without device assignments. Disable startup before moving or deleting the EXE.

## Building

Use Visual Studio 2022 C++ tools, a recent Windows SDK (10.0.26100 or newer), CMake and Ninja. Run `build.cmd` for the native release, automated tests and `dist\ScreenShift.exe`. Run `ScreenShift.exe --test-tray` in an interactive Windows session to test tray integration. `--test-colors` briefly shows the main window and tray menu against a contrasting background. It checks on-screen colors against both white and black backgrounds and writes the readings to `color-test.txt` in the working directory. The optional diagnostic commands write local device names and dialog previews to the current directory. Review these files before sharing them.
