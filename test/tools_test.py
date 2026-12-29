#!/usr/bin/env python3
"""tools/ 配下スクリプトの回帰テスト（標準ライブラリのみ）。"""
import importlib.util
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True

ROOT = Path(__file__).resolve().parent.parent


def load_module(name: str, rel: str):
  spec = importlib.util.spec_from_file_location(name, ROOT / rel)
  mod = importlib.util.module_from_spec(spec)
  spec.loader.exec_module(mod)
  return mod


class CheckReadmeAnchorsTest(unittest.TestCase):
  def test_slugify_preserves_consecutive_hyphens(self):
    mod = load_module("check_readme_anchors", "tools/check_readme_anchors.py")
    self.assertEqual(mod.slugify("`right` / `center`"), "right--center")
    self.assertEqual(mod.slugify("- edge -"), "--edge--")

  def test_headings_skip_fenced_code(self):
    mod = load_module("check_readme_anchors", "tools/check_readme_anchors.py")
    lines = ["```cpp", "## not heading", "```", "## real heading"]
    self.assertEqual(list(mod.headings(lines)), [(4, 2, "real heading")])

  def test_fix_does_not_duplicate_when_toc_is_last(self):
    mod = load_module("check_readme_anchors", "tools/check_readme_anchors.py")
    with tempfile.TemporaryDirectory() as tmp:
      readme = Path(tmp) / "README.md"
      readme.write_text("# title\n\n## 目次\n\n- [Section](#section)\n", encoding="utf-8")
      mod.README = readme
      old_argv = sys.argv
      sys.argv = ["check_readme_anchors.py", "--fix"]
      try:
        self.assertEqual(mod.main(), 0)
      finally:
        sys.argv = old_argv
      text = readme.read_text(encoding="utf-8")
      self.assertEqual(text.count("# title"), 1)
      self.assertEqual(text.count("## 目次"), 1)


class CheckReadmeExamplesTest(unittest.TestCase):
  def test_skip_consumes_non_cpp_fence_only(self):
    mod = load_module("check_readme_examples", "tools/check_readme_examples.py")
    text = "\n".join([
      "<!-- check: skip -->",
      "```text",
      "not cpp",
      "```",
      "```cpp",
      "int value = 1;",
      "```",
    ])
    blocks = mod.extract_blocks(text)
    self.assertEqual(len(blocks), 1)
    self.assertEqual(blocks[0][1], "int value = 1;")

  def test_skip_marker_inside_fence_is_ignored(self):
    mod = load_module("check_readme_examples", "tools/check_readme_examples.py")
    text = "\n".join([
      "```text",
      "check: skip",
      "```",
      "```cpp",
      "int value = 2;",
      "```",
    ])
    blocks = mod.extract_blocks(text)
    self.assertEqual(len(blocks), 1)
    self.assertEqual(blocks[0][1], "int value = 2;")

  def test_has_main_definition(self):
    mod = load_module("check_readme_examples", "tools/check_readme_examples.py")
    self.assertTrue(mod.has_main_definition("int main() { return 0; }"))
    self.assertTrue(mod.has_main_definition("auto main() -> int { return 0; }"))
    self.assertFalse(mod.has_main_definition("// int main() {}"))
    self.assertFalse(mod.has_main_definition("int mainvalue = 0;"))


class AmalgamateTest(unittest.TestCase):
  def test_resolve_detects_cycle(self):
    mod = load_module("amalgamate", "tools/amalgamate.py")
    with tempfile.TemporaryDirectory() as tmp:
      root = Path(tmp)
      (root / "a.hpp").write_text('#include "b.hpp"\n', encoding="utf-8")
      (root / "b.hpp").write_text('#include "a.hpp"\n', encoding="utf-8")
      old_root = mod.INCLUDE_ROOT
      mod.INCLUDE_ROOT = root
      try:
        with self.assertRaisesRegex(ValueError, "circular include detected: a.hpp -> b.hpp -> a.hpp"):
          mod.resolve("a.hpp", set())
      finally:
        mod.INCLUDE_ROOT = old_root

  def test_custom_output_without_custom_entry(self):
    with tempfile.TemporaryDirectory() as tmp:
      out = Path(tmp) / "custom.hpp"
      proc = subprocess.run(
        [sys.executable, str(ROOT / "tools/amalgamate.py"), "--output", str(out)],
        capture_output=True, text=True,
      )
      self.assertEqual(proc.returncode, 0, proc.stderr)
      self.assertTrue(out.exists())
      self.assertIn("frozenchars", out.read_text(encoding="utf-8"))

  def test_include_paths_are_posix(self):
    mod = load_module("amalgamate", "tools/amalgamate.py")
    target = mod.resolve_include_path("frozenchars/mod/all_basic.hpp", "string.hpp")
    self.assertNotIn("\\", target)
    self.assertTrue((ROOT / "include" / target).exists())


if __name__ == "__main__":
  unittest.main()
