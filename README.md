# evWii-sharpen

An Aroma plugin fork for the Nintendo Wii U that adds hardware-verified 4-tap `D1SCL` TV scaling filters to virtual Wii (vWii) mode alongside Full RGB range and 240p/288p progressive support.

Built upon **[GaryOderNichts](https://github.com/GaryOderNichts)**'s [evWii](https://github.com/GaryOderNichts/evwii) & [OpenDMCUFirm](https://github.com/GaryOderNichts/OpenDMCUFirm), **[Masana](https://github.com/Masana1)**'s `evWii-mod`, and `D1SCL` TV hardware scaler coefficient techniques from **[Super64 (BatMANe-Super64)](https://github.com/BatMANe-Super64)**'s [QuickResolution](https://github.com/BatMANe-Super64/-QuickResolution).

## Features

- **4 Selectable `D1SCL` TV Scaler Filters (4H/4V):** Custom 9-phase 4-tap scaling coefficient tables in `OpenDMCUFirm` (`source/dvo.c` & `source/dmcu.c`) engineered for clean 480p-to-1080p (`2.25x`) upscaling without ringing or grid artifacts:
  - **`Bilinear (Stock)`** — Standard smooth Wii U bilinear scaling.
  - **`Sharp Bilinear (2D)`** — Preserves crisp pixel edges with subtle sub-pixel blending, ideal for 2D sprite games.
  - **`Balanced Lanczos (Default)`** — Clean, sharp 4-tap detail across 3D and 2D games without haloing or ringing.
  - **`Sharp Lanczos (High)`** — Maximum edge definition and texture clarity for 480p/480i titles.
- **Full RGB Output (`0–255`):** Restores full-range RGB color output over HDMI in vWii mode.
- **240p / 288p Progressive Support:** Automatic progressive handling for classic 240p/288p Virtual Console and homebrew titles.
- **Custom Viewport & Overscan Adjustments:** Fine-tune vWii display cropping and aspect ratio directly from the Aroma plugin config menu.
- **Chroma Bleed Fix & Fast Power-Off:** Inherits OpenDMCUFirm's chroma bleed correction and 4-second power button force-off in vWii mode.
- **Seamless Settings Compatibility:** Uses the `evWii-mod` storage ID so existing `evWii-mod` users keep their saved configuration when upgrading.

## Installation

1. Download `evwii-sharpen.wps` from the [Releases](https://github.com/lemmingfactory/evWii-sharpen/releases) page.
2. Copy `evwii-sharpen.wps` to your SD card at:
   ```text
   sd:/wiiu/environments/aroma/plugins/evwii-sharpen.wps
   ```
   *(Remove `evwii.wps` or `evwii-mod.wps` from your `plugins` folder if previously installed so they do not conflict.)*
3. Boot into Aroma, open the **Wii U Plugin System Config Menu** (`L + D-Pad Down + Select`), select **evWii-sharpen**, and choose your preferred **TV Scaler Filter**.

## Building from Source

### 1. Aroma Plugin (`evwii-sharpen.wps`)
```bash
# Build the Docker image (once)
docker build . -t evwii-mod-builder

# Compile the plugin
docker run --rm -v "\${PWD}:/src" -w /src evwii-mod-builder bash -c "make clean && make"
```

### 2. Custom DMCU Firmware (`OpenDMCUFirm`)
The modified DMCU firmware source files are included under `OpenDMCUFirm/source/` (`dvo.c` and `dmcu.c`) and pre-compiled into `data/*.hex`. To rebuild `dmcu.d.hex` from `OpenDMCUFirm/`:
```bash
docker run --rm -v "\${PWD}:/src" -w /src garyodernichts/dmcubuilder make CUSTOM=1 PREFIX="wine /gnu-68hc1x/app/bin/m6811-elf-" SUFFIX=".exe"
```

## Credits & Special Thanks

- **[GaryOderNichts](https://github.com/GaryOderNichts)** — Original creator of [evWii](https://github.com/GaryOderNichts/evwii) and [OpenDMCUFirm](https://github.com/GaryOderNichts/OpenDMCUFirm).
- **[Masana](https://github.com/Masana1)** — Creator of [evWii-mod](https://github.com/Masana1/full-rgb-tv-wiiu) (Full RGB & 240p integration).
- **[Super64 (BatMANe-Super64)](https://github.com/BatMANe-Super64)** — `D1SCL` TV hardware scaler coefficient work in [QuickResolution](https://github.com/BatMANe-Super64/-QuickResolution).
- **[@vaguerant](https://github.com/vaguerant)** and **[@Ingunar](https://github.com/Ingunar)** — Original vWii hardware testing for `evWii`.

## License

This project is licensed under the **GNU General Public License v2.0** — see [LICENSE](LICENSE) for details.
