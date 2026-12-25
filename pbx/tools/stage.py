"""Verify Peppercorn, then adapt only a private, disposable SDK copy."""
import json
import os
import shlex
import shutil
import subprocess
import sys

from catalog_v2 import render
from compose import cc_table
from common import BADGE, BASE, CARD, PBX, PINS, ROOT, STOCK, check, require, sha

COMPONENTS = "sdk/nds/components"


def files(folder):
    require(folder.is_dir() and not folder.is_symlink(), "missing source directory")
    result = {}
    for f in sorted(folder.rglob("*")):
        require(not f.is_symlink() and (f.is_file() or f.is_dir()), "unexpected link or special file")
        if f.is_file():
            result[f.relative_to(folder).as_posix()] = sha(f.read_bytes())
    return result


def tree_hash(index):
    return sha(json.dumps(index, separators=(",", ":"), sort_keys=True).encode())


def dump(path, obj):
    path.write_text(json.dumps(obj, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def source_check():
    index = ROOT / "sdk/package_manifest.json"
    data = check(index.read_bytes(), PINS["sdk"], "Peppercorn package manifest")
    originals = files(ROOT / "sdk")
    originals.pop("package_manifest.json")
    spec = json.loads(data)
    require(len(originals) == 649 and originals == spec["files"], "unexpected Peppercorn SDK contents")
    for name in ("firmware", "features", "native", "platform"):
        directory = (ROOT if name == "firmware" else PBX) / name
        require(tree_hash(files(directory)) == PINS[name], f"{name} inputs changed")
    return spec


def hooks(sdk, b):
    path = sdk / "scripts/nds_ui/stock_api.json"
    spec = json.loads(path.read_bytes())
    for pos, name, sig in (
        (0x2822c, "global_register", "jal window_register_global_messages(table,count) with original return convention"),
        (0x4079e, "lcd", "jal lcd_transfer(x1,x2,y1,y2,u16 *pixels) in stock flush before lv_disp_flush_ready"),
    ):
        spec["entries"].append(dict(
            address=hex(pos), evidence="PBx GP-50 1.1.0, checked at build time against the authorized input",
            kind="hook_site", name="hook_pbx_" + name, signature=sig,
            stock_bytes=b[pos-0x10000:pos-0x10000+8].hex()))
    dump(path, spec)
    words = []
    for k, v in cc_table({"b": b}):
        words += [hex(k) + "u", "(uint32_t)(uintptr_t)gp50_pbx_family_cc" if v == 0x16920 else hex(v) + "u"]
    header = sdk / COMPONENTS / "platform/pbx_global_table.h"
    header.write_text("#define PBX_STOCK_ENTRIES " + ", ".join(words) + "\n", encoding="ascii")


def sources(tree):
    sdk = tree / "sdk"
    shutil.copytree(ROOT / "sdk", sdk)
    shutil.copytree(ROOT / "firmware", tree / "firmware")
    features = tree / "pbx/features"
    shutil.copytree(PBX / "features", features)
    # Keep the upstream package, original API pins and the Git checkout immutable.
    env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
    env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull, GIT_CEILING_DIRECTORIES=str(tree.parent))
    subprocess.run(["git", "apply", "--whitespace=error-all", PBX / "platform/sdk.patch"],
                   cwd=tree, check=True, env=env)
    scene = features / "pbx_scenes"
    platform = sdk / COMPONENTS / "platform"
    for name in ("chain.c", "control.c", "control.h", "font.inc", "lcd.c", "panel.h"):
        shutil.copyfile(PBX / "platform" / name, platform / name)
    text = (scene / "pbx_scenes.h").read_text(encoding="utf-8")
    (platform / "pbx_scenes.h").write_text(
        text.replace('#include "gp50.h"', '#include "../gp50.h"'), encoding="utf-8")
    header = check(render().encode(), PINS["catalog_header"], "scene dictionary")
    (scene / "pbx_scenes_catalog.h").write_bytes(header)
    # Keep stock GLOBAL. CPU usage remains available from PBx Resources.
    cpu = tree / "firmware/user_features/cpu_load/component.json"
    settings = json.loads(cpu.read_bytes())
    del settings["menu"], settings["callbacks"]["menu_value"]
    dump(cpu, settings)
    return sdk


def stage(tree, stock):
    spec = source_check()
    sdk = sources(tree)
    hooks(sdk, stock["b"])
    index = files(sdk)
    index.pop("package_manifest.json")
    old = spec["files"]
    changed = sorted(k for k in old.keys() | index.keys() if old.get(k) != index.get(k))
    require(changed == PINS["edited"], "unexpected SDK edit list")
    require(tree_hash(index) == PINS["staged_sdk"], "staged SDK fingerprint")
    require(tree_hash(files(tree / "firmware")) == PINS["staged_firmware"], "feature fingerprint")
    spec.update(files=index, pbx_local_only=dict(base_manifest=PINS["sdk"],
                platform="PBx Guitar GP-50 1.1.0", private_files=changed))
    dump(sdk / "package_manifest.json", spec)
    return sdk


def artwork(work, png):
    """Optional maintainer path on macOS. No original PNG is bundled."""
    check(png.read_bytes(), "c1ca53dac604b7bad73dddddb6ceec0af812b221e0d1c718795885dcd3777c6e",
          "PBx source artwork")
    badge = work / "badge.gif"
    for tool in ("badge", "logo"):
        subprocess.run(["xcrun", "clang", "-std=c11", "-Wall", "-Wextra", "-Werror",
                        "-framework", "CoreFoundation", "-framework", "CoreGraphics", "-framework", "ImageIO",
                        PBX / "tools" / (tool + ".c"), "-o", work / tool], check=True, timeout=60)
    subprocess.run([work / "badge", png, badge], check=True, timeout=30)
    card = subprocess.check_output([work / "logo", png], timeout=30)
    return check(badge.read_bytes(), BADGE, "badge"), check(card, CARD, "logo")


def build_base(tree, work, args, original, badge):
    """Use the pinned Peppercorn entry point. Do not alter its verifier or admission guards."""
    tools, runs = work / "bin", work / "runs"
    tools.mkdir()
    runs.mkdir()
    wrappers = {
        "python3": "#!/bin/sh\nexec " + shlex.quote(sys.executable) + ' -IBS "$@"\n',
        "mktemp": '#!/bin/bash\nset -eu\n[[ "$#" == 1 && "$1" == "-d" ]] || exit 2\n'
                  'exec /usr/bin/mktemp -d "$TMPDIR/peppercorn.XXXXXXXX"\n',
    }
    for name, script in wrappers.items():
        path = tools / name
        path.write_text(script, encoding="utf-8")
        path.chmod(0o700)
    (tools / "clang").symlink_to(args.clang)
    (work / "emblem.gif").write_bytes(check(badge, BADGE, "badge"))
    stock = work / "original.bin"
    stock.write_bytes(check(original, STOCK, "GP-50 1.1.0"))
    env = dict(os.environ, TMPDIR=str(runs), PYTHONNOUSERSITE="1", PYTHONDONTWRITEBYTECODE="1",
               PATH=str(tools) + os.pathsep + os.environ["PATH"], PYTHONHASHSEED="0",
               MOD="293", BOOT_GIF=str(work / "emblem.gif"))
    cmd = ["/bin/bash", tree / "firmware/build_custom.sh", stock, args.nds, args.lzo, args.arm,
           "Z1.1.0t", tree / "pbx/features/pbx_scenes", tree / "pbx/features/pbx_layout"]
    proc = subprocess.run(cmd, env=env, cwd=tree, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, text=True, timeout=600)
    if proc.returncode:
        raise RuntimeError(proc.stdout[-4500:].replace(str(work), "<build>"))
    latest_file, = runs.glob("*/work/my_build/latest.json")
    latest = json.loads(latest_file.read_bytes())
    runtime = latest_file.parents[2]
    report = json.loads((latest_file.parent / "sdk_build_result.json").read_bytes())
    folder = runtime / latest["folder"]
    manifest = json.loads((folder / "manifest.json").read_bytes())
    image = folder / "NOT_RELEASED_MOD293_MY_BUILD.bin"
    require(report["stock_sha256"] == STOCK and report["image_sha256"] == latest["image_sha256"]
            == manifest["image_sha256"] == BASE, "intermediate build identity")
    require(report["status"] == "built_not_hardware_qualified" and report["capture_player"] == "latest"
            and manifest["callback_resources"]["status"] == "pass" and report["compiler_dependencies"],
            "Peppercorn build gates")
    require(report["lzo_library_sha256"] == sha(args.lzo.read_bytes()), "LZO library mismatch")
    return check(image.read_bytes(), BASE, "intermediate"), runtime
