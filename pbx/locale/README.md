# PBx Guitar · fixed-language GP-50 builds

All three languages share one source tree. Choose one language at build time. Each file keeps that language through reboots and preset changes. There is no language page, runtime translation table or saved language preference. Changing the language requires a different image.

| Build switch | Device version | PBx text | HTFW bytes |
| --- | --- | --- | ---: |
| `--language en` | P1.1.0E | English | 1,521,782 |
| `--language es` | P1.1.0S | Español | 1,521,972 |
| `--language pt` | P1.1.0P | Português | 1,521,963 |

The version field at `0x140f34` holds eight bytes, including the NUL. The [pinned version validator](../../sdk/scripts/ui_theme.py#L139) allows a single suffix, so the filename carries the two-letter language code. The P labels also appeared on older builds. Identify this release by Base-V5 and the first 12 SHA-256 digits in each filename. Check the full digest below. E, S and P identify English, Spanish and Portuguese. The SDK fixes the middle digits at 1.1.0. Verify the full filename and checksum, especially on case-insensitive filesystems.

## Scene Nav

In Home, hold B to cycle **Preset Nav → Stomp → Scene Nav → Preset Nav**. In Scene Nav, tap A for the previous existing scene or B for the next. The sequence wraps, skips empty slots and stays put if only one exists. The yellow marker among three dots follows BASE, SC1 and SC2. No preset change or SAVE is triggered. Use K1 in the PBx menu to create a scene.

On Home, single-foot actions outside Tap now fire on release so a hold or chord cannot play a short action first. Tap still timestamps the press. Hold A for Tap. A+B still opens the tuner and holding A+B opens the looper. Leave Tap to use the three-mode cycle. The editor, other windows and their own foot controls remain stock.

The native Global setting still stores Patch (0) or Stomp (1). Entering Scene Nav returns the native setting to Patch and adds a temporary Home mode in RAM. Holding B once more drops the overlay. Reboot returns to the last persisted native mode, normally Patch after entering Scene Nav. Switching to Stomp in Global cancels the overlay when Home observes it. Reselecting an unchanged Patch value cannot signal an exit. Existing A/B assignments remain intact.

### Global mode storage

The 1.1.0 dispatcher at 0x474ae calls 0x4499a. The latter rejects 2 before writing GP−4076 (0x2001066c, offset 36 in the 101-byte stock Global block starting at GP−4112) and marking the block dirty. The SDK reserves GPFX per preset and binds it to the stock record CRC (gp50_features.h, lines 37–46). No versioned global PBx field with a safe write/readback contract was identified. No raw writes, borrowed bits, hidden preset or extra Global stores were introduced. A cold simulation restores native 0, 1 and 0 after Preset, Stomp and Scene respectively. The mode remains session-only by design.

### Implementation and test scope

Only five Home SDK calls change destination. The stock scanner registers keys 14/15 at 0x27b14. Window 3 uses 0x1b63cc. The two downs, two short releases and B hold call the original SDK first. Long releases, A hold, both chord callbacks, other windows and the global menu remain in place. The new handler checks the press and release, owner, preset epoch, active panel, gate and scene record before dispatching the existing recall command. Clock, the CC table and the editor remain unchanged.

The native setter 0x474ae calls 0x4499a, which rejects values above 1. The mode flag, marker and press bookkeeping reuse the inactive module-preview fields of this fixed UI. The SDK allocates no additional persistent storage. Stock 0x47526 drives blue (3) or the assigned Stomp colors (5/6). With the active-low RGB masks at 0x484a0 and initial off value 7, red plus green gives 4. Scene Nav uses 0x484f6 for both switches. Home leaves active blink sequences alone. The requested LED color is yellow.

The local instruction harness starts at 0x17bf8 with synthetic bitmaps and runs the FIFO, window dispatch, new callbacks, scene engine, LED slots and output shadow. Cases include one scan, 99/100 scans, repeats, overlapping chords in both orders, both Tap transitions and Global mode changes. The test also checks accepted versus fallback Stomp dispatch, wrap and missing scenes, explicit SAVE, cold restart, DLY refusal and 114 changed pixels on the rotated LCD path. Window activation, widgets, snapshot services, effect hardware, A/B binding services and storage remain modeled boundaries. The stock editor still interprets A/B using its native mode.

## Delay recovery

Use the existing SAVE dialog and scene picker. An accepted stage updates the cached record and scene identity. If a confirmed refusal leaves an incompatible draft, the same SAVE action reloads the verified **source** automatically. This may discard **all unsaved edits** in that preset. A coherent draft can remain in RAM. A short Home warning reads NOT SAVED, SIN GUARDAR or NÃO SALVO. An uncertain result retains VERIFY and DO NOT RETRY. The manual K1/K3 recovery has been removed.

## Verification and backup

The H build passed a physical save test with different DLY models in two scenes of one preset. The P rebuild was verified offline. **Keep a verified pre-V3 backup.** U1 cannot edit V5 Slapback scenes. J1 cannot edit V4 or V5 records. Pure, Analog, Tape, Ping Pong, Tube, Sweet Echo and Rev Echo can differ by scene with independent Sync. Slapback supports 20–300 ms and independent Trail. Keep a shared model when EXP, knobs or A/B parameter bindings own DLY. A Stomp bypass assignment can stay in place. The [migration and recovery guide](dly/README.md) explains refusal cases.

## Scope

Home → PARA opens the PBx menu. Turn K1 to apply BASE, SC1 or SC2 immediately. EXIT keeps the active sound. EDIT CHAIN opens the original editor. K2 and K3 stay inactive in the menu. An empty scene starts as a working copy. Existing scenes use the same guarded recall as CC104, including dirty-edit handling, readback and rollback. Only SAVE commits to a preset after the original name and number dialog. In Settings, scroll past Clock Source to select an inactive SC1 or SC2 for deletion. Deletion still requires confirmation.

In every mode, cyan 1 and gold 2 show which switch controls each visible module, even when bypassed. Both can be assigned. Home keeps only enabled modules or modules assigned to either stomp. Its next refresh reconstructs the displayed path from the full order, masks and live enable bits. Edit Chain is unchanged. The read-only snapshot uses the GP-50 1.1.0 mode getter (0x46f20 → 0x44994), the two little-endian masks at GP50_FOOTSWITCH_ASSIGN, and the assignment ownership rules of gp50_assignments_get and footswitch_ab_event. A valid A/B binding takes precedence over its toggle mask. Blocked or stale bindings suppress the badge. Badges describe assignments, not the result of a future press.

The build applies [live.patch](live.patch) and [engine.patch](dly/engine.patch) to a temporary copy of B. The language dictionary has 50 entries. Technical labels, original menus and preset names stay intact. Read the [DLY support and migration notes](dly/README.md) before using the private builds. [B](../README.md) remains available through the original build path.

## Check without a firmware file

Run from the repository root with Python 3.11 or later, Git and a C11 compiler. The host tests need no vendor firmware or private artwork. Use the NDS32 toolchain described in the [B instructions](../README.md) to check the link. Omit `--sanitize` if the host compiler has no ASan or UBSan.

```sh
python3 -IBS pbx/locale/check.py --language es --sanitize
for lang in en es pt
do
  python3 -IBS pbx/locale/check.py --language "$lang" --nds "$NDS_PREFIX" --sanitize || exit 1
done
```

Add `--screens /new/private/directory` to one command to export its 160 × 128 PNGs. Each palette has its own directory. The tests cover 136 states across four palettes, two clipping grids with guard words, 655 navigation events, 3,072 Home masks/modes, clock previews, cancellation, CC104, scene and EXP regressions. The filter-00 through filter-03 captures show the unfiltered path, filtered Home, MOD enabled and the transient warning. [Measurements](measurements.json) pin the host frame streams, cross-linked sections and private container identities.

## Compose a private image

Use an authorized GP-50 1.1.0 input and the exact retained or locally built [B](../README.md#full-local-verification-for-maintainers). B's SHA-256 is `a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323`. Building B from scratch also requires the private original artwork. The assembler accepts only B with that digest. It does not fetch inputs. Keep all firmware, artwork and generated files outside this checkout.

From the repository root, set `STOCK` to the authorized original BIN, `PBX_B` to the verified B image, `NDS_PREFIX` to the NDS32 toolchain prefix, `LZO_LIBRARY` to the liblzo2 shared library and `PRIVATE` to an existing private output directory outside the checkout. Use absolute paths. Run the command for the desired language. Omit the output argument to verify in memory. All three commands use the same toolchain and inputs.

```sh
# English · P1.1.0E
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language en --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0E-Base-V5-EN-a7478da8ea76.bin"

# Español · P1.1.0S
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language es --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0S-Base-V5-ES-c5412e871ee5.bin"

# Português · P1.1.0P
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language pt --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0P-Base-V5-PT-f07e08c5ea6a.bin"
```

Each output must be a new file. The command runs the host checks, links B and the requested variant, checks addresses, static frames and read-only sections, then verifies input identity, the stock and B round trips, header and region CRCs, region destinations and sizes, permitted byte spans, candidate readback and inverse reconstruction of B. C/G/F must match B exactly. The permitted changes relative to B are the version, linked control and display sections, the application tail, four PBx registry pointers, the matching event lookup address and five checked Home call targets. Compression can change the file length. No device or network service is needed.

| Device version | Header CRC16 | SHA-256 of the private BIN |
| --- | --- | --- |
| P1.1.0E | `d8f5` | `a7478da8ea768104eeaea7d8f8429a512be65b2d5f5991becde37ddaec8dd692` |
| P1.1.0S | `29f1` | `c5412e871ee59ce0ae3962895ca00cff26b9154786a293fb87b1b573dce144a0` |
| P1.1.0P | `4e0b` | `f07e08c5ea6ad41fef6c8f48deda2a3373e7d80f1fd3bf2b4463916c844ccbe1` |

## Bounds and recovery

| Section | EN used / free | ES used / free | PT used / free |
| --- | ---: | ---: | ---: |
| Display up to the lower mask | 9,108 / 8 | 8,992 / 124 | 8,972 / 144 |
| Control | 5,832 / 292 | 5,840 / 284 | 5,840 / 284 |
| Saving | 12,384 / 5,060 | 12,424 / 5,020 | 12,424 / 5,020 |

All entries are bytes. The lower mask occupies 1,974 bytes from `0x1a6fe0`, followed by a separate 62-byte gap. The display figures use the first contiguous boundary. ES and PT place read-only strings and 36 or 45 bytes of additional accents in a verified internal display gap. The linker keeps all four original mask holes clear. The executable adds no writable section. The UI stays at 160 bytes. The build checks 112 compiler frames and two zero-frame assembly adapters. The component arena stays at 1,280 bytes.

The separate private instruction tests exercised the packed callbacks, boot adapters and LCD against the host, using synthetic drivers and RAM-backed storage. The largest modeled SDK component path is 416 bytes, or 496/512 including 80 bytes of known GUI callers. This excludes interrupts, unmodeled operating-system and indirect calls, and the separate stock storage path. The public check command alone verifies static frames and pinned code identities. Hardware timing, audio, physical persistence and updater acceptance remain unverified for P1.1.0E, P1.1.0S and P1.1.0P.

Keep a separate verified B file, official stock file and preset backup for recovery. The inverse test reconstructs B in memory. Physical recovery requires an independently authorized installation and is outside these scripts. Do not distribute vendor firmware or derived containers. See [Peppercorn licensing](../../LICENSING.md).
