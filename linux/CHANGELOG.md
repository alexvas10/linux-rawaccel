# Changelog

## Unreleased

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
