# PBx Guitar · GP-50

**[PBx source, tests, build requirements and recovery](pbx/README.md)** · **[Build in English, Spanish or Portuguese](pbx/locale/README.md)**

This source-only fork contains PBx Guitar for the Valeton GP-50. It adds three scenes per preset, Home and editor integration, a scene-aware SAVE flow and clock-source selection. All language variants use the same source. Choose one at build time, with no on-device language selector.

| PBx menu language | Build flag | Device version |
| --- | --- | --- |
| English | `--language en` | P1.1.0E |
| Español | `--language es` | P1.1.0S |
| Português | `--language pt` | P1.1.0P |

**[Build and use · English, español, português](GUIDE.md)** · **[Changelog](CHANGELOG.md)**

This is **PBx Base · Base-V5**. Earlier builds reused the same P labels. Compare the complete [SHA-256 digest](pbx/locale/README.md) before using a locally built file. Back up your presets first.

## Scene Nav

In Home, hold B to cycle **Preset Nav → Stomp → Scene Nav → Preset Nav**. In Scene Nav both footswitches light yellow. Tap A for the previous existing scene or B for the next. The sequence wraps, skips empty slots and stays put if only one exists. The yellow marker among three dots follows BASE, SC1 and SC2. No preset change or SAVE is triggered. Use K1 in the PBx menu to create a scene.

On Home, single-foot actions outside Tap now fire on release so a hold or chord cannot play a short action first. Tap still timestamps the press. Hold A for Tap. A+B still opens the tuner and holding A+B opens the looper. Leave Tap to use the three-mode cycle. The editor, other windows and their own foot controls remain stock.

The native Global setting still stores Patch (0) or Stomp (1). Entering Scene Nav returns the native setting to Patch and adds a temporary Home mode in RAM. Holding B once more drops the overlay. Reboot returns to the last persisted native mode, normally Patch after entering Scene Nav. Switching to Stomp in Global cancels the overlay when Home observes it. Reselecting an unchanged Patch value cannot signal an exit. Existing A/B assignments remain intact.

**Testing scope.** The owner confirmed on a GP-50 running H1 that two scenes in one preset could save different delay models. Each P build matched H1 after decompression except for its one-byte version prefix. P was verified offline, including two reproducible builds per language. Physical updater acceptance and audio behavior on P are unverified. This fork distributes PBx source only. Build instructions require your own authorized firmware and local PBx inputs.

From Home, press PARA and turn the left knob (K1) to switch immediately between BASE, SC1 and SC2. EXIT keeps the current sound. EDIT CHAIN opens the original editor. MIDI CC104 recalls existing scenes with **0 = BASE, 1 = SC1, 2 = SC2**. Home shows enabled blocks and bypassed blocks assigned to either stomp. Numbered badges remain visible in every mode. Edit Chain keeps all blocks.

A preset can now use Pure in BASE, Analog in SC1 and Tape in SC2. Ping Pong, Tube, Sweet Echo and Rev Echo are also supported. These models support independent Sync settings, divisions and free times. Slapback has free time only (20–300 ms), with independent Tail (Trail). A confirmed SAVE refusal can reload the saved source automatically and discard unsaved edits. DLY parameters assigned to EXP, a knob or a footswitch A/B pair prevent independent model switching. Other blocks share their model across scenes. Read the [DLY guide](pbx/locale/dly/README.md) before testing.

A player reported smooth scene changes without an audible gap or click when the effect models stayed the same. Switching delay models can interrupt tails. Audio continuity across model changes still needs testing on a GP-50.

**Back up presets before saving in V3, V4 or V5.** U1 cannot edit V5 Slapback scenes. J1 cannot edit V4 or V5 records. K1 cannot edit V3 or V4. Keep a separate pre-V3 backup for rollback.

## Contributions

[Issues](https://github.com/psbarrales/PBx-Guitar/issues) and [pull requests](https://github.com/psbarrales/PBx-Guitar/pulls) are welcome. For bug reports, include the firmware version, build language and steps to reproduce the problem. For proposed fixes, include your test results. Use synthetic presets and keep firmware files, extracted assets, personal backups and credentials out of submissions.

PBx builds on [Peppercorn](https://github.com/sfranjou/Peppercorn) by Sebastian Franjou. The [MIT license](LICENSE) covers the original PBx code. The [licensing overview](LICENSING.md) describes upstream exceptions. Valeton firmware and material derived from it remain outside that grant.

The following is Sebastian Franjou's upstream Peppercorn README. Its hosted installer and releases are for Peppercorn. For PBx use the source instructions above.

---

# Peppercorn

Unofficial firmware mod and web tools for the Valeton GP-50.

Build the modified firmware in your browser using your copy of Valeton’s V1.1.0 file.

**[Install](https://sfranjou.com/gp50/installer/)** · [Editor](https://sfranjou.com/gp50/editor/) · [Trainer](https://sfranjou.com/gp50/trainer/) · [Captures](https://sfranjou.com/gp50/captures/) · [Uploader](https://sfranjou.com/gp50/uploader/)

<!-- PHOTO: assigned knobs on the home screen, or the gain-reduction meter -->

## Features

- LTTC captures (Lean Twin Trained Clippers): a higher-fidelity alternative to SnapTone for tone captures.
- Run LTTC capture and IR together, or two LTTC captures
- New parameter assignment menu: assign parameters to knobs on the home page or to footswtiches
- Expression pedal Auto Engage: turn effects when the expression pedal is in use
- Gain-reduction meters for gate and compressors
- New CPU panel in Global settings with CPU usage measurements
- New effects — Auto Swell and Cloud Verb
- An SDK to write your own features and effects

[Firmware release notes](RELEASE_NOTES.md) · [Website release notes](site/WEBSITE_RELEASE_NOTES.md)

## Install

1. Download the official GP-50 V1.1.0 firmware from Valeton's website.
2. Back up your presets.
3. Open the [installer](https://sfranjou.com/gp50/installer/), drop the V1.1.0 file on the page and download the result. The page checks your file first, and the finished firmware afterwards.
4. In Valeton Suite, start a firmware update and select the file you downloaded. Keep the pedal connected until the update finishes.
5. In Global settings → About, check that the Version screen matches the on-screen version listed for the release you chose in the installer.

## Can this brick the pedal?

I won't say it's impossible, but it is unlikely: this doesn't touch the bootloader at all, and firmware loading is done via the official Valeton Suite loader.
Reverting back is just a matter of reloading the official V1.1.0 firmware via Valeton Suite.

If the pedal freezes / won't start, you can force reboot the pedal or load it in bootloader mode. See the [recovery steps](https://sfranjou.com/gp50/#recovery)

In the course of making this mod, I've done a number of foolish things to my GP50, but it's always been really easy to recover.
I've also gigged several times with earlier versions of this firmware without issue. However, use it at your own risk → [disclaimer](#disclaimer)

## What data is collected?

Although the firmware is built from a file you provide, it all happens locally, and LTTC captures are trained in browser. None of it leaves your browser. The only analytics I collect is a firmware download count.

## Build your own

The Peppercorn SDK builds a complete firmware image from your official GP-50 V1.1.0 file and your own C code. The release’s features and effects are included as source. The builder places the code and data and checks imports, stack use and memory limits.

- **Pedal features** run on the NDS32 main processor. Use C and a `component.json` manifest to react to knobs and footswitches, change effect parameters, save settings per preset, add screen controls, or exchange messages with a computer over USB. [Developer guide](sdk/sdk/DEVELOPER_GUIDE.md)
- **Audio effects** run on the ARM audio processor. Use C and an `effect.json` manifest to add an effect to NR, PRE, MOD, DLY or RVB, with up to eight parameters and access to the pedal’s tempo. [Audio effect quickstart](sdk/sdk/ARM_QUICKSTART.md)

You’ll need the official GP-50 V1.1.0 `.bin`, Python 3.11+, liblzo2, Clang, Arm GNU binutils and an NDS32 GCC toolchain. The build has been tested on macOS. [SDK setup](sdk/README.md) · [NDS32 toolchain](sdk/sdk/NDS_TOOLCHAIN.md)

From the repository root, copy the sample USB feature and build it into Peppercorn:

```sh
cp -R sdk/sdk/nds/components/user_examples/answer my_answer
firmware/build_custom.sh "/path/to/Valeton GP-50 V1.1.0.bin" \
  /path/to/nds32-toolchain/prefix /path/to/liblzo2.dylib \
  /path/to/arm-none-eabi/bin Z1.1.0a my_answer
```

Add more feature or effect folders at the end of the command. A folder with the same name as a bundled feature or effect replaces it in the build. The script prints the image path and SHA-256. `Z1.1.0a` is the version shown on the pedal.

To rebuild the **Peppercorn v0.2.0** firmware (About: **A1.1.0j**), run `firmware/build.sh` with the same first four arguments. See the [release notes](RELEASE_NOTES.md#peppercorn-v020-on-screen-version-a110j) and [build checksum](QA_PREVIEW.md#reproduce-the-reviewed-firmware). The bundled browser installer offers **v0.2.0** and keeps **v0.1.0** available.

## What's in this repository

- `firmware/`: this release's features + effects, build scripts
- `sdk/`: the SDK
- `site/`: web tools, JavaScript API (`site/gp50/`)
- `trainer/`: NAM player + data service sources

## Preparing a release

The firmware and website use independent SemVer versions.

- **Firmware** uses tags such as `v0.2.0`. Update `RELEASE_NOTES.md` and its
  copy under `site/`, and put the new patch entry first in
  `site/installer/releases.json`. List the version shown on the pedal alongside
  the firmware version. Verify that the installer reconstructs the reviewed
  image from the official stock file before tagging.
- **Website** uses tags such as `web-v0.1.0`. Make web tool changes under
  `site/`, add a new `## Website vX.Y.Z` entry at the top of
  `site/WEBSITE_RELEASE_NOTES.md`, and update the website version link in
  `site/index.html`. Bump the website version for changes to the web tools.
  The installer release list tracks the available firmware versions.

The website update is manual. From a clean checkout of the website, use its
`scripts/sync-peppercorn.sh` to preview and import the published tag.
The website records the exact commit it imported.

## Credits and license

- MIT. The installer is GPL-2.0 (miniLZO). See [Licensing](LICENSING.md).
- Captures trained from TONE3000 captures. See the source credits in [captures.json](site/captures/captures.json).
- Cloud Verb is a port of the Mutable Instruments Clouds reverb by Emilie Gillet. The trainer uses [Neural Amp Modeler](https://github.com/sdatkinson/NeuralAmpModelerCore) code. See the [site credits](site/THIRD_PARTY.md) and [SDK third-party notices](sdk/sdk/FEATURE_THIRD_PARTY.md).
- This repository contains no Valeton code or assets.

## Disclaimer

This project is independent and is not affiliated with, endorsed by, or supported by Valeton or its parent company.
The software is provided “as is”, without warranty of any kind. Installing modified firmware is at your own risk; it may
void your warranty and could make the pedal unusable. The authors are not liable for any damage or loss. Keep a copy of
the official V1.1.0 firmware so you can return to it. All product names and trademarks belong to their owners.
