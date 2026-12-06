#!/usr/bin/env python3
"""Regression tests for macOS bundle inspection output encoding."""
from __future__ import annotations

import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch


SCRIPT = Path(__file__).parents[2] / ".github/scripts/check_macos_bundle_dependencies.py"
SPEC = importlib.util.spec_from_file_location("check_macos_bundle_dependencies", SCRIPT)
assert SPEC and SPEC.loader
VALIDATOR = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(VALIDATOR)


class BundleInspectionTests(unittest.TestCase):
    def test_file_description_with_invalid_utf8(self) -> None:
        check_output = subprocess.check_output
        for description, expected in (
            (b"data, description \x91\n", False),
            (b"Mach-O 64-bit executable arm64, description \x91\n", True),
            (b"Mach-O universal binary\n", True),
        ):
            with self.subTest(description=description):
                def inspect(arguments, **kwargs):
                    self.assertEqual(arguments, ("file", "-b", "sample"))
                    return check_output(
                        (sys.executable, "-c", f"import sys; sys.stdout.buffer.write({description!r})"),
                        **kwargs,
                    )

                with patch.object(VALIDATOR.subprocess, "check_output", side_effect=inspect):
                    self.assertEqual(VALIDATOR.is_macho(Path("sample")), expected)

    def test_file_command_failure_is_not_suppressed(self) -> None:
        error = subprocess.CalledProcessError(1, ("file", "-b", "sample"))
        with patch.object(VALIDATOR.subprocess, "check_output", side_effect=error):
            with self.assertRaises(subprocess.CalledProcessError):
                VALIDATOR.is_macho(Path("sample"))

    def test_bundle_skips_resource_but_still_rejects_missing_dependency(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            bundle = Path(directory) / "Perastage.app"
            macos = bundle / "Contents/MacOS"
            macos.mkdir(parents=True)
            gui = macos / "Perastage"
            cli = macos / "perastage-cli"
            resource = bundle / "Contents/resource.txt"
            for path in (gui, cli, resource):
                path.touch()

            inspected = set()
            described = set()
            dependency = "/usr/lib/libSystem.B.dylib"

            def inspect(arguments, **kwargs):
                tool, option, filename = arguments
                path = Path(filename)
                if tool == "file":
                    self.assertFalse(kwargs.get("text", False))
                    described.add(path)
                    return b"data \x91\n" if path == resource else b"Mach-O 64-bit executable arm64\n"
                self.assertEqual(tool, "otool")
                self.assertTrue(kwargs.get("text"))
                self.assertNotEqual(path, resource)
                if option == "-L":
                    inspected.add(path)
                    return f"{filename}:\n\t{dependency} (compatibility version 1.0.0)\n"
                self.assertEqual(option, "-l")
                return ""

            with patch.object(VALIDATOR.subprocess, "check_output", side_effect=inspect):
                VALIDATOR.check(bundle)
                self.assertEqual(inspected, {gui, cli})
                self.assertIn(resource, described)
                dependency = "@loader_path/missing.dylib"
                with self.assertRaisesRegex(RuntimeError, "Unresolved or external dependency"):
                    VALIDATOR.check(bundle)


if __name__ == "__main__":
    unittest.main()
