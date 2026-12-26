# PBx Guitar · fixed-language GP-50 builds

All three languages share one source tree. Choose one language at build time. Each file keeps that language through reboots and preset changes. There is no language page, runtime translation table or saved language preference. Changing the language requires a different image.

| Build switch | Device version | PBx text | HTFW bytes |
| --- | --- | --- | ---: |
| `--language en` | D1.1.0E | English | 1,519,488 |
| `--language es` | D1.1.0S | Español | 1,519,688 |
| `--language pt` | D1.1.0P | Português | 1,519,676 |

The version field at `0x140f34` holds eight bytes, including the NUL. The [pinned version validator](../../sdk/scripts/ui_theme.py#L139) allows a single suffix, so the filename carries the two-letter language code. The prefix D identifies the independent delay experiment. E, S and P identify English, Spanish and Portuguese. The SDK fixes the middle digits at 1.1.0. Verify the full filename and checksum, especially on case-insensitive filesystems.

## Candidate status and backup

EN, ES and PT share the same DLY V3 code. Hardware validation is pending. **Keep a verified pre-V3 backup.** Older builds cannot edit V3 scene data. Try the new behavior on a disposable copy first.

Pure, Analog, Tape, Ping Pong, Tube, Sweet Echo and Rev Echo can differ by scene with Sync off. Remove DLY parameter mappings to EXP, knobs or A/B pairs before attempting to change models. A Stomp bypass assignment can stay in place. Other blocks retain one shared model each. The [migration and recovery guide](dly/README.md) explains refusal cases.

## Scope

Home → PARA opens the PBx menu. Turn K1 to apply BASE, SC1 or SC2 immediately. EXIT keeps the active sound. EDIT CHAIN opens the original editor. K2 and K3 stay inactive in the menu. An empty scene starts as a working copy. Existing scenes use the same guarded recall as CC104, including dirty-edit handling, readback and rollback. Only SAVE commits to a preset after the original name and number dialog. In Settings, scroll past Clock Source to select an inactive SC1 or SC2 for deletion. Deletion still requires confirmation.

In Stomp mode, cyan 1 and gold 2 show which switch controls each visible module, even when bypassed. Both can be assigned. Patch mode has no badges. The read-only snapshot uses the GP-50 1.1.0 mode getter (0x46f20 → 0x44994), the two little-endian masks at GP50_FOOTSWITCH_ASSIGN, and the assignment ownership rules of gp50_assignments_get and footswitch_ab_event. A valid A/B binding takes precedence over its toggle mask. Blocked or stale bindings suppress the badge. Badges describe assignments, not the result of a future press.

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

Add `--screens /new/private/directory` to one command to export its 160 × 128 PNGs. Each palette has its own directory. The tests cover 129 states across four palettes, two clipping grids with guard words, 655 navigation events, clock previews, cancellation, CC104, scene and EXP regressions and the original B Home. English matches 488 B reference frames. Twelve more exercise the DLY rejection label. Sixteen more views check exact pixels inside and outside the badges. [Measurements](measurements.json) pin the host frame streams, cross-linked sections and private container identities.

## Compose a private image

Use an authorized GP-50 1.1.0 input and the exact retained or locally built [B](../README.md#full-local-verification-for-maintainers). B's SHA-256 is `a5ad01a81dc4eb9cfa8957931d07c2689849ca1f5f84ff93e3d0dda9bb6e2323`. Building B from scratch also requires the private original artwork. The assembler accepts only B with that digest. It does not fetch inputs. Keep all firmware, artwork and generated files outside this checkout.

From the repository root, set `STOCK` to the authorized original BIN, `PBX_B` to the verified B image, `NDS_PREFIX` to the NDS32 toolchain prefix, `LZO_LIBRARY` to the liblzo2 shared library and `PRIVATE` to an existing private output directory outside the checkout. Use absolute paths. Run the command for the desired language. Omit the output argument to verify in memory. All three commands use the same toolchain and inputs.

```sh
# English · D1.1.0E
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language en --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-D1.1.0E-DLY-EN.bin"

# Español · D1.1.0S
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language es --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-D1.1.0S-DLY-ES.bin"

# Português · D1.1.0P
python3 -IBS pbx/locale/build.py "$STOCK" --base-b "$PBX_B" \
  --language pt --nds "$NDS_PREFIX" --lzo "$LZO_LIBRARY" \
  --output "$PRIVATE/PBx-Guitar-GP50-D1.1.0P-DLY-PT.bin"
```

Each output must be a new file. The command runs the host checks, links B and the requested variant, checks addresses, static frames and read-only sections, then verifies input identity, the stock and B round trips, header and region CRCs, region destinations and sizes, permitted byte spans, candidate readback and inverse reconstruction of B. C/G/F must match B exactly. The permitted changes relative to B are the version, linked control and display sections, the application tail, four PBx registry pointers and the matching event lookup address. Compression can change the file length. No device or network service is needed.

| Device version | Header CRC16 | SHA-256 of the private BIN |
| --- | --- | --- |
| D1.1.0E | `fc17` | `6949d5b1042d5e557de999d13c88d1f56c9312a46f7a83f65ed74fe5490f10f7` |
| D1.1.0S | `fea5` | `c8c8a1d38d34531723fae0d879028c821a7782bfe1a97ee4ef60afdfb4be1789` |
| D1.1.0P | `6daa` | `411528aca892d062dad40eb5136408a327a80995213f5047faf68d09af1ad2dc` |

## Bounds and recovery

| Section | EN used / free | ES used / free | PT used / free |
| --- | ---: | ---: | ---: |
| Display up to the lower mask | 9,096 / 20 | 8,980 / 136 | 8,960 / 156 |
| Control | 5,832 / 292 | 5,840 / 284 | 5,840 / 284 |
| Saving | 9,144 / 8,300 | 9,184 / 8,260 | 9,184 / 8,260 |

All entries are bytes. The lower mask occupies 1,974 bytes from `0x1a6fe0`, followed by a separate 62-byte gap. The display figures use the first contiguous boundary. ES and PT place read-only strings and 36 or 45 bytes of additional accents in a verified internal display gap. The linker keeps all four original mask holes clear. The executable adds no writable section. The UI stays at 160 bytes. The build checks 97 compiler frames and two zero-frame assembly adapters. The component arena stays at 1,280 bytes.

The separate private instruction tests exercised the packed callbacks, boot adapters and LCD against the host, using synthetic drivers and RAM-backed storage. The largest modeled call path is 424/512 bytes, excluding interrupts and unmodeled operating-system and indirect calls. The public check command alone verifies static frames and pinned code identities. Hardware timing, audio, physical persistence and updater acceptance remain unverified for D1.1.0E, D1.1.0S and D1.1.0P.

Keep a separate verified B file, official stock file and preset backup for recovery. The inverse test reconstructs B in memory. Physical recovery requires an independently authorized installation and is outside these scripts. Do not distribute vendor firmware or derived containers. See [Peppercorn licensing](../../LICENSING.md).
