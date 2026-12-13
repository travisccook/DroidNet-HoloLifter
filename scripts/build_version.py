# HoloLifter -- PlatformIO pre: extra script (platformio.ini: extra_scripts).
# Copyright (c) 2026 Travis Cook.  SPDX-License-Identifier: MIT
#
# Defines HOLOLIFTER_COMMIT, the second half of the version the lift announces
# (include/config.h: HOLOLIFTER_VERSION = HOLOLIFTER_VERSION_BASE "-" HOLOLIFTER_COMMIT), so two
# builds never share one version. The same scheme as DroidNet-FlthyHPs scripts/wdp_fw.py:
#   `git rev-parse --short=7 HEAD`   the commit
#   + "-dirty"                       when `git status --porcelain` lists anything outside release/
#                                    (tools/make_release.py's own output; it uses the same rule)
#   "unknown"                        when git fails (no git, not a checkout)
# env.StringifyMacro() does the quoting (PlatformIO docs, build_flags: Stringification).
import subprocess

Import("env")  # noqa: F821 -- SCons builtin

PROJECT_DIR = env.subst("$PROJECT_DIR")  # noqa: F821


def git(*args):
    return subprocess.check_output(
        ["git", *args], cwd=PROJECT_DIR, stderr=subprocess.DEVNULL
    ).decode("utf-8").strip()


try:
    commit = git("rev-parse", "--short=7", "HEAD")
    if git("status", "--porcelain", "--", ".", ":(exclude)release"):
        commit += "-dirty"
except (OSError, subprocess.CalledProcessError):
    commit = "unknown"

env.Append(CPPDEFINES=[("HOLOLIFTER_COMMIT", env.StringifyMacro(commit))])  # noqa: F821
print("HOLOLIFTER_COMMIT = %s" % commit)
