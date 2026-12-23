# Changelog

## v1.7.1-linux.3

The GUI now matches the Windows one.

### Fixed

- **Linear mode works.** It was rejected with "exponent must be greater than 1" in v1.7.1-linux.2, and gave invalid results before that.
- Loading settings and applying them again no longer changes them. Natural limits of 1 or less were raised to 1.001, and values were rounded to six decimals.
- Separate X and Y settings are recognized when loaded, instead of Apply replacing Y with X.
- Lp Norm is available in Whole mode, where it applies, and Domain is no longer hidden.
- Reset turns acceleration off, as on Windows. It used to reload the active settings. Your saved settings are kept.
- The Y/X ratio lock works.
- The menus stay in the window on desktops with a global menu bar, where they could end up hidden.
- The last mouse move is shown on the Velocity and Gain charts as well, and takes the mouse's DPI into account.

### Added

- Device Menu, for per-mouse DPI, polling rate and turning acceleration off.
- The "Current" column shows the settings in effect.
- Themes, using the same files as the Windows version.
- X and Y lines on one chart when Whole mode treats them differently.
- Invalid settings open a message saying what is wrong, including the exact point in a look up table.
- GUI tests that run against the daemon's connection code.

### Changed

- Output DPI is now Sens Multiplier, as on Windows. A multiplier of 1 is an Output DPI of 1000.
- Charts show the settings in effect and update when you click Apply, not while you type.
- Chart range and poll rate moved to Charts → Scale by Mouse Settings.
- Angle snapping and the speed cap moved to a "More" section.

## v1.7.1-linux.2

### Check your sensitivity after updating

- **DPI normalization was inverted.** If you set a device DPI other than 0 or 1000, your sensitivity and curve will change with this version. They now match Windows. At 1600 DPI, for example, the old scaling was about 2.6 times too high.

### Fixed

- Applying settings from the GUI no longer deletes every profile except the first.
- The polling rate and "constant time interval" settings now take effect.
- Settings with invalid values are rejected with a message, and the current settings stay active. If the file is invalid at startup, the daemon runs with acceleration off and logs why.
- Movement right after a click or scroll is timed correctly instead of assuming 1 ms.
- Clock adjustments no longer affect the measured mouse speed.
- `settings.json` reloads after being saved by editors that replace the file.
- Daemon messages appear in the journal right away instead of when it exits.
- Reinstalling restarts the daemon, so updates take effect immediately.

### Added

- All profiles are loaded, and `devices` entries can assign one to a specific mouse.
- `devices` entries match by vendor and product number as well as by name, so entries exported from Windows work.
- Tests for loading settings and choosing profiles.
