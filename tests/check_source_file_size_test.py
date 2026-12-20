#!/usr/bin/env python3
"""Exercise source-size limit and hotspot ratchet behavior."""

from __future__ import annotations

import json
import sys
import tempfile
import unittest
from pathlib import Path

import check_source_file_size as guard

CHECK_CPP = "--cpp" in sys.argv
if CHECK_CPP:
    sys.argv.remove("--cpp")
    from cpp_health import audit_cpp


class SourceFileSizePolicyTest(unittest.TestCase):
    """Validate ordinary, grandfathered, excluded, and malformed policy cases."""

    def setUp(self) -> None:
        """Create a minimal isolated repository and policy for each test."""
        self.temporary_directory = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary_directory.name)
        self.policy = {
            "schema_version": 1,
            "default_max_lines": 5,
            "source_suffixes": [".cpp", ".h"],
            "excluded_prefixes": ["third_party/", "tests/fixtures/"],
            "hotspots": {"src/hotspot.cpp": 8},
        }

    def tearDown(self) -> None:
        """Remove the isolated repository after each test."""
        self.temporary_directory.cleanup()

    def write_lines(self, relative: str, count: int) -> None:
        """Write a source fixture with the requested physical line count."""
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("line\n" * count, encoding="utf-8")

    def errors_for(self, relative: str, count: int) -> list[str]:
        """Audit one source fixture and return its diagnostics."""
        self.write_lines(relative, count)
        if relative != "src/hotspot.cpp":
            self.write_lines("src/hotspot.cpp", 8)
        errors, _ = guard.audit(self.root, sorted({relative, "src/hotspot.cpp"}), self.policy)
        return errors

    def test_ordinary_file_below_threshold_passes(self) -> None:
        """Accept an ordinary source below the default maximum."""
        self.assertEqual([], self.errors_for("src/ordinary.cpp", 4))

    def test_ordinary_file_above_threshold_fails(self) -> None:
        """Reject an ordinary source above the default maximum."""
        self.assertIn("default limit of 5", "\n".join(self.errors_for("src/ordinary.cpp", 6)))

    def test_hotspot_at_baseline_passes(self) -> None:
        """Accept a hotspot exactly at its recorded baseline."""
        self.assertEqual([], self.errors_for("src/hotspot.cpp", 8))

    def test_hotspot_reduction_requires_review(self) -> None:
        """Consolidate verified reductions without writing policy changes."""
        path = "src/hotspot.cpp"
        self.assertIn("lower the baseline to 7", self.errors_for(path, 7)[0])
        self.assertEqual(8, self.policy["hotspots"][path])
        self.policy["hotspots"][path] = 7
        self.assertEqual([], self.errors_for(path, 7))
        self.assertIn("hotspot baseline of 7", self.errors_for(path, 8)[0])
        self.assertIn("remove the hotspot", self.errors_for(path, 5)[0])
        del self.policy["hotspots"][path]
        self.assertEqual([], self.errors_for(path, 5))

    def test_hotspot_above_baseline_fails(self) -> None:
        """Reject growth beyond a hotspot's recorded baseline."""
        self.assertIn("hotspot baseline of 8", "\n".join(self.errors_for("src/hotspot.cpp", 9)))

    def test_excluded_and_non_source_paths_are_ignored(self) -> None:
        """Ignore vendor, fixture, and non-C/C++ tracked paths."""
        files = ["third_party/vendor.cpp", "tests/fixtures/large.cpp", "docs/large.md", "src/hotspot.cpp"]
        for relative in files:
            self.write_lines(relative, 20 if relative != "src/hotspot.cpp" else 8)
        errors, inspected = guard.audit(self.root, files, self.policy)
        self.assertEqual([], errors)
        self.assertEqual(1, inspected)

    def test_malformed_policy_is_rejected(self) -> None:
        """Reject invalid hotspot limits in the versioned policy data."""
        policy_path = self.root / "policy.json"
        malformed = dict(self.policy)
        malformed["hotspots"] = {"src/hotspot.cpp": "eight"}
        policy_path.write_text(json.dumps(malformed), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "integer limit above"):
            guard.load_policy(policy_path)


@unittest.skipUnless(CHECK_CPP, "pass --cpp with the Linux policy dependencies")
class CppHealthTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def check(self, sources, baseline):
        for name, content in sources.items():
            (self.root / name).write_text(content, encoding="utf-8")
        snapshot = json.dumps(baseline)
        errors = audit_cpp(self.root, set(sources), baseline)
        self.assertEqual(snapshot, json.dumps(baseline))
        return "\n".join(errors)

    def test_function_limits_and_reviewed_reductions(self):
        def source(size):
            return {"a.cpp": "void A::run() {\n" + "  tick();\n" * (size - 2) + "}\n"}

        old = {"a.cpp": {"lines A::run": 203}}
        self.assertFalse(self.check(source(200), {}))
        self.assertIn("limit 200", self.check(source(201), {}))
        self.assertFalse(self.check(source(203), old))
        self.assertIn("limit 203", self.check(source(204), old))
        self.assertIn("tighten", self.check(source(202), old))
        self.assertFalse(self.check(source(202), {"a.cpp": {"lines A::run": 202}}))
        self.assertIn("remove", self.check({}, old))

    def test_one_function_cannot_pay_for_another(self):
        def body(name, lines):
            return f"void {name}() {{\n" + "  tick();\n" * (lines - 2) + "}\n"

        baseline = {"a.cpp": {"lines first": 203, "lines second": 203}}
        errors = self.check({"a.cpp": body("first", 202) + body("second", 204)}, baseline)
        self.assertIn("lines first = 202", errors)
        self.assertIn("lines second = 204 (limit 203)", errors)

    def test_calls_are_local_to_service_and_file(self):
        source = """void run() {
          // Other::Get()
          auto text = R"(Other::Instance())";
          fetch(42);
          Object::Get(42);
          core::ConfigManager :: Get(/* default */);
          Context context(ConfigManager::Get());
        }
        Object &Object::Instance() { return object; }
        """
        baseline = {"a.cpp": {"ConfigManager::Get": 2}}
        self.assertFalse(self.check({"a.cpp": source}, baseline))
        errors = self.check({"a.cpp": "void run() { Log::Instance(); }", "b.cpp": source}, baseline)
        self.assertIn("a.cpp: ConfigManager::Get", errors)
        self.assertIn("a.cpp: Log::Instance = 1", errors)
        self.assertIn("b.cpp: ConfigManager::Get = 2", errors)
        self.assertIn("limit 0", errors)
        self.assertFalse(self.check({"a.cpp": "void run() {}"}, {}))
        (self.root / "gui").mkdir()
        self.assertIn("forbidden", self.check({"gui/a.cpp": source},
                                              {"gui/a.cpp": {"ConfigManager::Get": 2}}))


if __name__ == "__main__":
    unittest.main()
