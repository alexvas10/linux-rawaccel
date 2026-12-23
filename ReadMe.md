# Raw Accel for Linux

Mouse acceleration for Linux, using the acceleration code from [Raw Accel](https://github.com/RawAccelOfficial/rawaccel), the Windows mouse acceleration driver. It runs as a background daemon (`rawacceld`) with a Qt6 GUI for editing your curve.

> **This is an unofficial port.** It is not affiliated with or supported by the Raw Accel developers. Please report Linux problems here, not to the original project. Looking for the Windows version? Get it from [RawAccelOfficial/rawaccel](https://github.com/RawAccelOfficial/rawaccel).

## Features

- **Same acceleration code as Windows:** Linear, Classic, Jump, Natural, Synchronous, Power and lookup table modes, plus rotation, angle snapping and anisotropy.
- **Uses your Windows settings:** copy `settings.json` to `/etc/rawaccel/settings.json`. Invalid settings are rejected with a message instead of being applied.
- **Per-device settings:** set the DPI and polling rate of each mouse, or turn acceleration off for it, under Advanced → Device Menu.
- **No kernel module:** works through `libevdev` and `uinput`, so nothing needs rebuilding after a kernel update.
- **The same GUI as Windows:** the same options, menus and charts, and it reads Windows theme files.
- **Starts at boot** through systemd, with real-time scheduling to keep latency low.

### Differences from Windows

- The daemon loads your settings at boot, so Reset turns acceleration off only until you apply again or the daemon restarts.
- The GUI has a few extras: angle snapping and the input speed cap (under More), a log-scale chart axis, and a theme that follows your desktop.
- The Windows driver is signed and designed with anti-cheat in mind. **That does not carry over to this port**, which creates a virtual mouse. Check the rules of the games you play.

---

## Installation

There are two install paths depending on your distro.

### Option A — Pre-built Binary (Arch Linux / Manjaro only)

Download `rawaccel-linux-x64.tar.gz` from the [Releases](../../releases) page, extract it, and run:

```bash
tar -xzvf rawaccel-linux-x64.tar.gz
cd rawaccel-linux-x64
sudo ./install-binary.sh
```

> **Note:** This binary was compiled on Arch Linux. If it fails with library errors on your system, use Option B instead.

---

### Option B — Build from Source (All Distros)

**Step 1 — Install build dependencies for your distro:**

| Distro | Command |
|---|---|
| **Ubuntu / Debian / Pop!\_OS / Mint** | `sudo apt install cmake build-essential libevdev-dev qt6-base-dev qt6-charts-dev` |
| **Fedora / Nobara** | `sudo dnf install cmake gcc-c++ libevdev-devel qt6-qtbase-devel qt6-qtcharts-devel` |
| **Arch / Manjaro / EndeavourOS** | `sudo pacman -S cmake libevdev qt6-base qt6-charts` |
| **openSUSE** | `sudo zypper install cmake gcc-c++ libevdev-devel qt6-base-devel qt6-charts-devel` |

**Step 2 — Clone and install:**

```bash
git clone https://github.com/alexvas10/linux-rawaccel
cd linux-rawaccel/linux
sudo ./install/install.sh
```

The script builds, installs the daemon and GUI to `/usr/local/bin`, sets up the systemd service, and loads the `uinput` kernel module.

---

### Post-install (both options)

Add your user to the `input` group so the GUI can connect to the daemon:

```bash
sudo usermod -aG input $USER
```

Then **log out and back in**, and launch the GUI:

```bash
rawaccel-gui
```

---

## Important: Disable Compositor Acceleration

If your mouse feels faster than expected after installing, your desktop environment is applying its own acceleration curve **on top of** rawaccel's output. You must disable it.

**Hyprland** — add to `~/.config/hypr/hyprland.conf`:
```
input {
    accel_profile = flat
}
device {
    name = rawaccel
    accel_profile = flat
    sensitivity = 0
}
```

**KDE Plasma** — System Settings → Input Devices → Mouse → Pointer Acceleration → set to **None**

**GNOME** — run in terminal:
```bash
gsettings set org.gnome.desktop.peripherals.mouse accel-profile flat
```

**X11 (any desktop)** — add to `~/.xinitrc` or your X11 autostart:
```bash
xinput set-prop "rawaccel" "libinput Accel Profile Enabled" 0 1
```

---

## Useful Commands

```bash
# Check daemon status
systemctl status rawaccel

# View daemon logs live
journalctl -u rawaccel -f

# Restart daemon (not needed after editing settings.json; changes load automatically)
sudo systemctl restart rawaccel

# Settings file location
/etc/rawaccel/settings.json
```

---

## Multiple Mice and Profiles

To change the DPI or polling rate of one mouse, or turn acceleration off for it, open **Advanced → Device Menu** in the GUI, select the mouse and tick **Override defaults**.

As on Windows, the GUI edits the first profile, and any mouse without its own entry uses it. To give a mouse a different profile, edit its entry in `/etc/rawaccel/settings.json`:

```json
"devices": [
  {
    "name": "Logitech G502",
    "profile": "my second profile",
    "id": "HID\\VID_046D&PID_C08B",
    "config": {
      "disable": false,
      "DPI (normalizes input speed unit: counts/ms -> in/s)": 1600,
      "Polling rate Hz (keep at 0 for automatic adjustment)": 0
    }
  }
]
```

An entry applies if either the vendor and product numbers in `id` or the exact `name` match, and the first match wins. Entries exported from Windows match by `id`. The daemon logs the name, numbers and chosen profile of every mouse it finds:

```bash
journalctl -u rawaccel | grep "using profile"
```

---

## Themes

Pick a theme from the **Themes** menu. To make your own, copy one of the files in `~/.config/rawaccel/themes`, change its name and colors, and restart the GUI. Themes made for the Windows version work too.

---

## Development

The port lives in `linux/`. `common/` holds the acceleration code shared with Raw Accel and is kept unmodified so upstream changes merge cleanly. The remaining directories are the original Windows sources.

```bash
cmake -S linux -B linux/build
cmake --build linux/build -j$(nproc)
ctest --test-dir linux/build --output-on-failure
```

For what each acceleration setting does, see the original [guide](doc/Guide.md) and [FAQ](doc/FAQ.md). Both were written for Windows. Changes to the port are listed in the [changelog](linux/CHANGELOG.md).

## Credits

Raw Accel was created by simon (driver and acceleration logic) and \_m00se\_ (GUI, gain features, acceleration types), with Sidiouth (primary tester and sounding board), TauntyArmordillo (originator of the ideas behind the Synchronous and Natural curve types) and Kovaak (brought them together).

Released under the [MIT License](LICENSE).
