#!/usr/bin/env python3
"""Package a HoloLifter build for an update over the WCB mesh relay.

Run after `pio run` (or `pio run -e esp32thing_plus_rollbacktest` for the bench rollback image):

    python3 tools/make_release.py [--env esp32thing_plus_rollbacktest]

Writes the image and manifest.json (the shared DroidNet relay format: chip family, image marker,
size, SHA-256, version) that DroidNetSignalBooster tools/mesh_ota_send.py checks before it sends
anything. esp32thing_plus goes to release/ (committed: the image holds no credential, the mesh
password lives in NVS) with the whole-flash factory image beside it; the rollback-test image goes
to release/rollbacktest/ (git-ignored, bench only).

It refuses an image that lacks the marker or the exact version this commit stamps into it, and a
tree with uncommitted changes outside release/ (unless --allow-dirty, for bench images only).
Copyright (c) 2026 Travis Cook. SPDX-License-Identifier: MIT
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys

DEFAULT_ENV = "esp32thing_plus"
OTA_ENVS = ("esp32thing_plus", "esp32thing_plus_rollbacktest")
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FW_FIELD_MAX = 27                                   # WcbCore WdpIdentity: char fw[28]
IMAGE_MARKER = "DROIDNET-IMAGE:HoloLifter:thingplus"   # IMAGE_MARKER in lib/RelayOta/RelayOtaCore.h
TOOLCHAIN = "pio run (pioarduino 55.03.312-1, Arduino-ESP32 3.3.12)"


def read_version_base(config_text):
    m = re.search(r'#define\s+HOLOLIFTER_VERSION_BASE\s+"([^"]+)"', config_text)
    if not m:
        raise ValueError("HOLOLIFTER_VERSION_BASE not found in include/config.h")
    return m.group(1)


def full_version(base, commit):
    """What the lift announces: HOLOLIFTER_VERSION_BASE "-" HOLOLIFTER_COMMIT (include/config.h)."""
    version = f"{base}-{commit}"
    if len(version) > FW_FIELD_MAX:
        raise ValueError(f"version {version} is {len(version)} characters; the mesh keeps "
                         f"{FW_FIELD_MAX}. Shorten HOLOLIFTER_VERSION_BASE.")
    return version


def check_marker_in_image(image):
    """The lift refuses an image without its marker at END; refuse it here, before sending."""
    if IMAGE_MARKER.encode() not in image:
        raise ValueError(f"the image does not contain {IMAGE_MARKER}: it is not a HoloLifter "
                         "build (or predates relay OTA). Rebuild it, then run this again.")


def check_version_in_image(image, version):
    """The image must carry the version the manifest claims (the lift announces it), whole: a C
    string ends in NUL, so 1.0.2-abc1234 does not match an image stamped 1.0.2-abc1234-dirty."""
    if version.encode() + b"\0" not in image:
        raise ValueError(f"the image does not contain version {version}: it is a stale build "
                         "or was built from another commit. Rebuild it, then run this again.")


def check_clean(commit, allow_dirty):
    """A release names one commit. An image built from an uncommitted tree is refused unless
    allow_dirty (--allow-dirty: bench images only, never committed)."""
    if commit.endswith("-dirty") and not allow_dirty:
        raise ValueError("the tree has uncommitted changes outside release/: commit them, rebuild, "
                         "then run this again (or pass --allow-dirty for a bench-only image)")


def suffix(env):
    return env[len(DEFAULT_ENV):].replace("_", "-")   # "" or "-rollbacktest"


def bin_name(env):
    return "hololifter" + suffix(env) + ".bin"


def out_dir(env):
    return os.path.join(ROOT, "release") if env == DEFAULT_ENV else os.path.join(ROOT, "release", suffix(env)[1:])


def build_bin_path(env):
    if env not in OTA_ENVS:
        raise ValueError(f"{env} is not a firmware env (one of: {', '.join(OTA_ENVS)})")
    return os.path.join(ROOT, ".pio", "build", env, "firmware.bin")


def _file_entry(name, data):
    return {"file": name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def build_manifest(image, version, commit, env=DEFAULT_ENV, factory=None):
    if not image:
        raise ValueError("firmware image is empty")
    version += suffix(env)                           # 1.0.2-abc1234-rollbacktest: never a release
    m = {
        "node": "HoloLifter",
        "version": version,
        "built_from_commit": commit,
        "env": env,
        "board": "esp32thing_plus",
        "chip_family": 0,
        "image_marker": IMAGE_MARKER,
        "toolchain": TOOLCHAIN,
        "tested_on_hardware": False,
        "ota_requires": "a WCB switched on and in range (the new image must hear the mesh within "
                        "30 s of booting, or it rolls back), the lift standing still, and its power "
                        "left on for 2 minutes after the update (a restart before that brings the "
                        "old version back)",
        "ota": {
            "method": "wcb-relay",
            "packet_types": {"begin": 20, "data": 21, "ack": 22, "end": 23, "abort": 24},
            "data_payload": 192,
        },
        "files": {"ota": _file_entry(bin_name(env), image)},
    }
    if env == DEFAULT_ENV:
        # mesh_ota_send.py asks after END; #HL:INFO replies need "mesh reply on" (the default). It
        # asks once the new image's trial is over (lib/RelayOta/UpdateTrial.h): only then is it kept.
        m["confirm"] = {"ask": ";w{target},#HLI", "expect": r"ver={version}(?:\s|$)",
                        "after_s": 135, "tries": 4, "every_s": 10}
    if factory:
        m["files"]["factory"] = _file_entry("hololifter" + suffix(env) + ".factory.bin", factory)
    return m


# release/ is this script's output, not a source: changes there never make a build "-dirty".
# scripts/build_version.py stamps with the same pathspec.
STATUS_ARGS = ("status", "--porcelain", "--", ".", ":(exclude)release")


def is_dirty(porcelain):
    """True if `git status --porcelain` lists a change outside release/."""
    for line in porcelain.splitlines():
        path = line[3:].strip().strip('"')
        if path and path != "release" and not path.startswith("release/"):
            return True
    return False


def _git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True,
                          check=True).stdout.strip()


def _factory_image(env):
    """The whole-flash image for offset 0x0 that the pioarduino build writes beside the app."""
    p = os.path.join(os.path.dirname(build_bin_path(env)), "firmware.factory.bin")
    if not os.path.isfile(p):
        raise ValueError(f"no factory image at {p}: rebuild with `pio run -e {env}`")
    with open(p, "rb") as f:
        return f.read()


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--env", default=DEFAULT_ENV, choices=OTA_ENVS,
                    help="PlatformIO env whose image to package (default %(default)s)")
    ap.add_argument("--allow-dirty", action="store_true",
                    help="package an image built from an uncommitted tree (bench only; never commit it)")
    args = ap.parse_args()
    env = args.env
    src = build_bin_path(env)
    if not os.path.isfile(src):
        sys.exit(f"no build at {src}: run `pio run -e {env}` first")
    with open(src, "rb") as f:
        image = f.read()
    with open(os.path.join(ROOT, "include", "config.h")) as f:
        base = read_version_base(f.read())
    commit = _git("rev-parse", "--short=7", "HEAD")   # as scripts/build_version.py stamps the build
    if is_dirty(_git(*STATUS_ARGS)):
        commit += "-dirty"
    try:
        check_clean(commit, args.allow_dirty)
        version = full_version(base, commit)
        check_version_in_image(image, version)
        check_marker_in_image(image)
        factory = _factory_image(env) if env == DEFAULT_ENV else None
    except ValueError as e:
        sys.exit(str(e))
    out = out_dir(env)
    os.makedirs(out, exist_ok=True)
    shutil.copyfile(src, os.path.join(out, bin_name(env)))
    m = build_manifest(image, version, commit, env, factory)
    if factory:
        with open(os.path.join(out, m["files"]["factory"]["file"]), "wb") as f:
            f.write(factory)
    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump(m, f, indent=2)
        f.write("\n")
    print(os.path.join(out, "manifest.json"))
    if commit.endswith("-dirty"):
        print("WARNING: --allow-dirty: built from an uncommitted tree; never commit this release.")


if __name__ == "__main__":
    main()
