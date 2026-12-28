# Homebrew Shelf

A Nintendo 3DS app that lists the CIA files in one preset Archive.org item
(`GBA-CIA-3DS`) and installs them over Wi-Fi. It needs a 3DS with custom firmware (Luma3DS).

The list loads from Archive.org when the app starts. The selected CIA is streamed over HTTPS
straight into the 3DS installer, which rejects anything that is not a normal application.
Only install CIA files you are legally entitled to use.

## Build on GitHub (nothing to install)

1. Push to `main`, open the **Actions** tab and wait for **Build** to finish.
2. Download `homebrew-shelf` from the run's page and unzip it.

To publish a new version, create a release on GitHub with a new tag such as `v1.0.1`.
The build adds the files to it after a few minutes.

## Build on your computer

1. Install [devkitPro](https://devkitpro.org/wiki/Getting_Started) with the 3DS tools.
2. Install the libraries: `(dkp-)pacman -S 3ds-dev 3ds-curl 3ds-mbedtls 3ds-zlib 3ds-jansson citro2d`
3. Run `make` in this folder.

## Install

- CIA: in FBI on the 3DS, choose **Remote Install**, then **Scan QR Code**, and scan `qr.png`.
  It always installs the newest release.
- 3DSX: copy `homebrew-shelf.3dsx` to the `3ds` folder on the SD card, then open it from the
  Homebrew Launcher.

## Controls

| Control | Action |
| --- | --- |
| D-Pad | Move |
| L / R | Page |
| A | Install (asks first) |
| B | Back, or cancel a download |
| X | Search |
| Touch | Tap the search bar or the Install button |
| START | Exit |

If the app says it can't verify the server, check the date and time on the 3DS.
