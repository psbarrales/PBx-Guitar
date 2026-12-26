# PBx Guitar · fixed-language GP-50 builds

All three languages share one source tree. Choose one language at build time. Each file keeps that language through reboots and preset changes. There is no language page, runtime translation table or saved language preference. Changing the language requires a different image.

| Build switch | Device version | PBx text | HTFW bytes |
| --- | --- | --- | ---: |
| `--language en` | P1.1.0e | English | 1,516,331 |
| `--language es` | P1.1.0s | Español | 1,516,299 |
| `--language pt` | P1.1.0p | Português | 1,516,258 |

The version field at `0x140f34` holds eight bytes, including the NUL. The [pinned version validator](../../sdk/scripts/ui_theme.py#L139) allows a single suffix, so the filename carries the two-letter language code. The prefix P identifies PBx. The lowercase suffix e, s or p identifies the new English, Spanish or Portuguese test image. The SDK fixes the middle digits at 1.1.0. Verify the full filename and checksum, especially on case-insensitive filesystems.

## Scope

Home → PARA opens the PBx menu. Turn K1 to apply BASE, SC1 or SC2 immediately. EXIT keeps the active sound. EDIT CHAIN opens the original editor. K2 and K3 stay inactive in the menu. An empty scene starts as a working copy. Existing scenes use the same guarded recall as CC104, including dirty-edit handling, readback and rollback. Only SAVE commits to a preset after the original name and number dialog. In Settings, scroll past Clock Source to select an inactive SC1 or SC2 for deletion. Deletion still requires confirmation.

In Stomp mode, cyan 1 and gold 2 show which switch controls each visible module, even when bypassed. Both can be assigned. Patch mode has no badges. The read-only snapshot uses the GP-50 1.1.0 mode getter (0x46f20 → 0x44994), the two little-endian masks at GP50_FOOTSWITCH_ASSIGN, and the assignment ownership rules of gp50_assignments_get and footswitch_ab_event. A valid A/B binding takes precedence over its toggle mask. Blocked or stale bindings suppress the badge. Badges describe assignments, not the result of a future press.

The build applies [live.patch](live.patch) to a temporary copy of B. The two additional functions use free executable space after the SAVE renderer. The assignment flags occupy previously unused high bits of the UI block tags. No record or persistent preferences change.

The generator substitutes 49 entries in private copies of the PBx LCD and SAVE renderers. Technical labels, preset names, model names and original Valeton menus retain B's behavior. The GP-50 editor, GLOBAL, tuner, drum, looper, startup artwork, DSP, scene records, MIDI mappings, clock service, EXP and storage logic stay on B. Stock text can still appear in English. This branch supersedes the session selector experiment at `8f34634dd48e1323439dc85d4d71d5dd2f44f368`. The [B build](../README.md) remains available unchanged.

## Check without a firmware file

Run from the repository root with Python 3.11 or later, Git and a C11 compiler. The host tests need no vendor firmware or private artwork. Use the NDS32 toolchain described in the [B instructions](../README.md) to check the link. Omit `--sanitize` if the host compiler has no ASan or UBSan.

```sh
python3 -IBS pbx/locale/check.py --language es --sanitize
for lang in en es pt
do
  python3 -IBS pbx/locale/check.py --language "$lang" --nds "$NDS_PREFIX" --sanitize || exit 1
done
```

Add `--screens /new/private/directory` to one command to export its 160 × 128 PNGs. Each palette has its own directory. The tests cover 129 states across four palettes, two clipping grids with guard words, 655 navigation events, clock previews, cancellation, CC104, scene and EXP regressions and the original B Home. English matches the 500 unchanged B reference frames. Sixteen more views check exact pixels inside and outside the badges. [Measurements](measurements.json) pin the host frame streams, cross-linked sections and private container identities.

## Compose a private image

Use an authorized GP-50 1.1.0 input and the exact retained or locally built [B](../README.md#full-local-verification-for-maintainers). B's SHA-256 is `a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323`. Building B from scratch also requires the private original artwork. The assembler accepts only B with that digest. It does not fetch inputs. Keep all firmware, artwork and generated files outside this checkout.

From the repository root, set `STOCK` to the authorized original BIN, `PBX_B` to the verified B image, `NDS_PREFIX` to the NDS32 toolchain prefix, `LZO_LIBRARY` to the liblzo2 shared library and `PRIVATE` to an existing private output directory outside the checkout. Use absolute paths. Run only the command for the desired language, or run all three to produce three independent images:

```sh
# English · P1.1.0e
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language en --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0e-K1-EN.bin"

# Español · P1.1.0s
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language es --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0s-K1-ES.bin"

# Português · P1.1.0p
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language pt --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-P1.1.0p-K1-PT.bin"
```

Omit `--output` to validate in memory. Output must be a new file. The command runs the host checks, links B and the requested variant, checks addresses, static frames and read-only sections, then verifies input identity, the stock and B round trips, header and region CRCs, region destinations and sizes, permitted byte spans, candidate readback and inverse reconstruction of B. C/G/F must match B exactly. Only the version, linked control and display sections, and the application tail containing the SAVE renderer and new helpers may differ from B. Compression can change the file length. No device or network service is needed.

| Device version | Header CRC16 | SHA-256 of the private BIN |
| --- | --- | --- |
| P1.1.0e | `2d4e` | `a4b55c355faa16e4e65c888007aac535c7e3cb62236f94f2937ad635a2d16521` |
| P1.1.0s | `edfa` | `a5c1283f9f4061ff12e4289150520a15a24e5c33b910dfed3a55fd3827d0b18c` |
| P1.1.0p | `421f` | `45e5b0515ec0c7e1ea57ae5d85c5b70271daa5ed45daf521845ed2e35ed818ba` |

## Bounds and recovery

| Section | EN used / free | ES used / free | PT used / free |
| --- | ---: | ---: | ---: |
| Display up to the lower mask | 9,096 / 20 | 8,980 / 136 | 8,960 / 156 |
| Control | 5,832 / 292 | 5,840 / 284 | 5,840 / 284 |
| Saving | 5,420 / 12,024 | 5,460 / 11,984 | 5,460 / 11,984 |

All entries are bytes. The lower mask occupies 1,974 bytes from `0x1a6fe0`, followed by a separate 62-byte gap. The display figures use the first contiguous boundary. ES and PT place read-only strings and 36 or 45 bytes of additional accents in a verified internal display gap. The linker keeps all four original mask holes clear. The executable adds no writable section. The UI stays at 160 bytes with all 68 existing static frame sizes preserved. The new snapshot and badge helpers use separate frames of 64 and 48 bytes.

The separate private instruction tests exercised the packed callbacks, boot adapters and LCD against the host, using synthetic drivers and RAM-backed storage. The largest modeled call path is 424/512 bytes, excluding interrupts and unmodeled operating-system and indirect calls. The public check command alone verifies static frames and pinned code identities. Hardware timing, audio, physical persistence and updater acceptance remain unverified for P1.1.0e, P1.1.0s and P1.1.0p.

Keep a separate verified B file, official stock file and preset backup for recovery. The inverse test reconstructs B in memory. Physical recovery requires an independently authorized installation and is outside these scripts. Do not distribute vendor firmware or derived containers. See [Peppercorn licensing](../../LICENSING.md).
