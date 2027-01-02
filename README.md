# evWii-sharpen

An Aroma plugin fork for Wii U that upgrades vWii video output with custom 4-tap D1SCL hardware scaling filters alongside 240p/288p progressive support.  It was designed so that people can set their Wii U at 1080p and leave it there, while adding better upscaling to the vWii output, replacing the soft look of Nintendo's default bilinear filter. 

Built upon [GaryOderNichts](https://github.com/GaryOderNichts)'s [evWii](https://github.com/GaryOderNichts/evwii) & [OpenDMCUFirm](https://github.com/GaryOderNichts/OpenDMCUFirm), [Masana](https://github.com/Masana1)'s [evWii-mod](https://github.com/Masana1/full-rgb-tv-wiiu), and D1SCL scaler techniques from [Super64](https://github.com/BatMANe-Super64)'s [QuickResolution](https://github.com/BatMANe-Super64/-QuickResolution).

## Key Features
- **Four D1SCL Scaling Profiles:** Choose between Stock Bilinear, Sharp Bilinear (2D sprites), Balanced Lanczos (default), and Sharp Lanczos (high detail).
- **Color Range (`16–235` / `0–255`):** Runs vWii in standard limited-range RGB on its own; pair with Masana's [Full.RGB.TV.wps](https://github.com/Masana1/full-rgb-tv-wiiu/releases) to enable full-range `0–255` output over HDMI (untested).
- **Retro & Display Controls:** Includes automatic `240p`/`288p` progressive handling, chroma bleed fixes, viewport cropping adjustments, and a 4-second power button shutdown.
- **Settings Compatibility:** Shares the existing storage ID so current users retain saved display settings.

## Display Note
Set your Wii U output to **1080p** for best results—the 4-tap filter tables target `2.25x` scaling from `480p` to `1080p` (`720p` and `480p` profiles are planned).

## Setup
1. Grab `evwii-sharpen.wps` from the [Releases](https://github.com/lemmingfactory/evWii-sharpen/releases) page.
2. Put it in `sd:/wiiu/environments/aroma/plugins/` and delete any older `evwii.wps` or `evwii-mod.wps` files.
3. Boot Aroma, press **L + D-Pad Down + Select**, and pick your preferred filter inside the **evWii-sharpen** menu.

## Credits
- **GaryOderNichts** — Original creator of evWii & OpenDMCUFirm
- **Masana** — Creator of evWii-mod
- **Super64** — QuickResolution D1SCL coefficients
- **@vaguerant** & **@Ingunar** — Original vWii hardware testing

Licensed under [GPL-2.0](LICENSE).
