#!/usr/bin/env python3
"""Tests for make_release.py: the manifest a mesh relay OTA reads, and the checks on the image.
Run: python3 -B -m unittest discover -s tools -p 'test_make_release.py' -v"""
import hashlib
import os
import re
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import make_release as release  # noqa: E402

MARK = b"DROIDNET-IMAGE:HoloLifter:thingplus"


class Version(unittest.TestCase):
    def test_reads_the_base_from_config_h(self):
        self.assertEqual(release.read_version_base('#define HOLOLIFTER_VERSION_BASE "1.0.2"\n'), "1.0.2")

    def test_missing_base_is_an_error(self):
        with self.assertRaises(ValueError):
            release.read_version_base('#define HOLOLIFTER_VERSION "1.0.2"\n')

    def test_full_version_is_base_dash_commit(self):
        # Two builds never share one version: the board announces base "-" commit.
        self.assertEqual(release.full_version("1.0.2", "abc1234"), "1.0.2-abc1234")

    def test_full_version_must_fit_the_wdp_fw_field(self):
        with self.assertRaises(ValueError):
            release.full_version("1.0.2-a-very-long-base", "abc1234-dirty")

    def test_config_h_builds_the_version_from_the_stamp(self):
        with open(os.path.join(ROOT, "include", "config.h")) as f:
            text = f.read()
        self.assertRegex(text, r'#define\s+HOLOLIFTER_VERSION\s+HOLOLIFTER_VERSION_BASE\s+"-"\s+HOLOLIFTER_COMMIT')
        release.read_version_base(text)

    def test_every_firmware_env_runs_the_stamp_script(self):
        with open(os.path.join(ROOT, "platformio.ini")) as f:
            ini = f.read()
        env = ini.split("[env:esp32thing_plus]", 1)[1].split("\n[", 1)[0]
        self.assertRegex(env, r"(?m)^extra_scripts\s*=\s*pre:scripts/build_version\.py")
        self.assertTrue(os.path.isfile(os.path.join(ROOT, "scripts", "build_version.py")))


class Dirty(unittest.TestCase):
    # release/ holds this script's own output: writing it must not make the next build "-dirty".
    def test_release_outputs_do_not_count(self):
        self.assertFalse(release.is_dirty(" M release/manifest.json\n?? release/rollbacktest/\n"))
        self.assertFalse(release.is_dirty(""))

    def test_source_changes_count(self):
        self.assertTrue(release.is_dirty(" M src/main.cpp\n"))
        self.assertTrue(release.is_dirty(" M release/manifest.json\n?? tools/new.py\n"))
        self.assertTrue(release.is_dirty("?? releases.txt\n"))

    def test_stamp_script_uses_the_same_rule(self):
        with open(os.path.join(ROOT, "scripts", "build_version.py")) as f:
            self.assertIn(":(exclude)release", f.read())
        with open(os.path.join(ROOT, "tools", "make_release.py")) as f:
            self.assertIn(":(exclude)release", f.read())


class Clean(unittest.TestCase):
    # A release names one commit: an image built from an uncommitted tree is refused unless
    # the caller says --allow-dirty (bench images only).
    def test_dirty_refused(self):
        with self.assertRaises(ValueError):
            release.check_clean("abc1234-dirty", allow_dirty=False)

    def test_dirty_allowed_when_asked(self):
        release.check_clean("abc1234-dirty", allow_dirty=True)

    def test_clean_passes(self):
        release.check_clean("abc1234", allow_dirty=False)


class Image(unittest.TestCase):
    def test_marker_matches_the_firmware(self):
        with open(os.path.join(ROOT, "lib", "RelayOta", "RelayOtaCore.h")) as f:
            m = re.search(r'IMAGE_MARKER\[\]\s*=\s*"([^"]+)"', f.read())
        self.assertEqual(release.IMAGE_MARKER, m.group(1))
        self.assertEqual(release.IMAGE_MARKER.encode(), MARK)

    def test_image_without_marker_refused(self):
        with self.assertRaises(ValueError):
            release.check_marker_in_image(b"\xe9" + b"x" * 300)
        with self.assertRaises(ValueError):
            release.check_marker_in_image(b"DROIDNET-IMAGE:FlthyHPs:qtpys3")
        release.check_marker_in_image(b"\xe9junk" + MARK + b"junk")

    def test_image_without_version_refused(self):
        with self.assertRaises(ValueError):
            release.check_version_in_image(b"1.0.2-0000000", "1.0.2-abc1234")
        release.check_version_in_image(b"..1.0.2-abc1234\0..", "1.0.2-abc1234")

    def test_dirty_image_does_not_pass_as_clean(self):
        # Built with edits, then `git checkout .`: the image says -dirty, the tree is clean.
        with self.assertRaises(ValueError):
            release.check_version_in_image(b"..1.0.2-abc1234-dirty\0..", "1.0.2-abc1234")


class Manifest(unittest.TestCase):
    IMG = b"\xe9" + b"\x00" * 500 + MARK
    FACT = b"\xe9factory"

    def test_shared_relay_format(self):
        m = release.build_manifest(self.IMG, "1.0.2-abc1234", "abc1234", factory=self.FACT)
        self.assertEqual(m["node"], "HoloLifter")
        self.assertEqual(m["version"], "1.0.2-abc1234")
        self.assertEqual(m["built_from_commit"], "abc1234")
        self.assertEqual(m["env"], "esp32thing_plus")
        self.assertEqual(m["chip_family"], 0)
        self.assertEqual(m["image_marker"], "DROIDNET-IMAGE:HoloLifter:thingplus")
        self.assertIs(m["tested_on_hardware"], False)
        self.assertEqual(m["ota"]["method"], "wcb-relay")
        self.assertEqual(m["ota"]["packet_types"], {"begin": 20, "data": 21, "ack": 22, "end": 23, "abort": 24})
        self.assertEqual(m["ota"]["data_payload"], 192)
        ota = m["files"]["ota"]
        self.assertEqual(ota, {"file": "hololifter.bin", "size": len(self.IMG),
                               "sha256": hashlib.sha256(self.IMG).hexdigest()})
        fac = m["files"]["factory"]
        self.assertEqual(fac["file"], "hololifter.factory.bin")
        self.assertEqual(fac["sha256"], hashlib.sha256(self.FACT).hexdigest())

    def test_confirm_asks_the_lift_what_it_runs(self):
        # tools/mesh_ota_send.py: after END, ask; a match must come after the trial (TRIAL_RUN_MS in
        # lib/RelayOta/UpdateTrial.h, from the new image's start), or a restart could still undo it.
        c = release.build_manifest(self.IMG, "1.0.2-abc1234", "abc1234")["confirm"]
        self.assertEqual(c["ask"], ";w{target},#HLI")
        self.assertNotRegex("#HL:INFO ver=1.0.2-abc1234-dirty board=x",
                            c["expect"].replace("{version}", re.escape("1.0.2-abc1234")))
        with open(os.path.join(release.ROOT, "lib/RelayOta/UpdateTrial.h")) as f:
            trial_s = int(re.search(r"TRIAL_RUN_MS\s*=\s*(\d+)", f.read()).group(1)) / 1000
        self.assertGreaterEqual(c["after_s"], trial_s + 10)
        reply = "#HL:INFO ver=1.0.2-abc1234 board=ESP32ThingPlus slot=app1"
        self.assertRegex(reply, c["expect"].replace("{version}", re.escape("1.0.2-abc1234")))
        self.assertNotRegex("#HL:INFO ver=1.0.2-abc12345 board=x",
                            c["expect"].replace("{version}", re.escape("1.0.2-abc1234")))

    def test_no_factory_entry_without_a_factory_image(self):
        m = release.build_manifest(self.IMG, "1.0.2-abc1234", "abc1234")
        self.assertNotIn("factory", m["files"])

    def test_rollbacktest_is_never_mistaken_for_a_release(self):
        env = "esp32thing_plus_rollbacktest"
        m = release.build_manifest(self.IMG, "1.0.2-abc1234", "abc1234", env=env)
        self.assertEqual(m["version"], "1.0.2-abc1234-rollbacktest")
        self.assertEqual(m["env"], env)
        self.assertEqual(m["files"]["ota"]["file"], "hololifter-rollbacktest.bin")
        self.assertNotIn("confirm", m)       # it never reaches the mesh: it must roll back
        self.assertNotEqual(release.out_dir(env), release.out_dir("esp32thing_plus"))

    def test_empty_image_refused(self):
        with self.assertRaises(ValueError):
            release.build_manifest(b"", "1.0.2-abc1234", "abc1234")

    def test_unknown_env_refused(self):
        with self.assertRaises(ValueError):
            release.build_bin_path("native")


if __name__ == "__main__":
    unittest.main()
