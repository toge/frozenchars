#!/usr/bin/env python3
"""README の ```cpp ブロックを抽出してコンパイル可否を判定する検証スクリプト。

使い方: python3 tools/check_readme_examples.py [--fix-list]
出力: 失敗ブロックの開始行番号と理由
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
# CXX でコンパイラを差し替えられる（CI は対応下限の g++-14 を指定する）
CXX = os.environ.get("CXX", "g++")
PRELUDE = (
    '#include "frozenchars.hpp"\n'
    "using namespace frozenchars;\n"
    "using namespace frozenchars::literals;\n"
    "namespace fops = frozenchars::ops;\n"
)


def extract_blocks(text: str):
    blocks = []
    lines = text.splitlines()
    skipping = False
    i = 0
    while i < len(lines):
        if "check: skip" in lines[i] and not skipping:
            # 意図的にコンパイルエラーになる例は次のコードフェンス 1 つを読み飛ばす
            skipping = True
            i += 1
            continue
        m_fence = re.match(r"^\s*(`{3,}|~{3,})(.*)$", lines[i])
        if not m_fence:
            if skipping and "check: skip" in lines[i]:
                pass
            i += 1
            continue
        fence = m_fence.group(1)
        info = m_fence.group(2).strip()
        close_re = re.compile(r"^\s*" + re.escape(fence[0]) + "{" + str(len(fence)) + r",}\s*$")
        start = i + 1
        i += 1
        body = []
        while i < len(lines) and not close_re.match(lines[i]):
            body.append(lines[i])
            i += 1
        i += 1
        if skipping:
            skipping = False
            continue
        if fence[0] == "`" and info == "cpp":
            blocks.append((start, "\n".join(body)))
    return blocks


def has_main_definition(body: str) -> bool:
    return re.search(r"(?m)^\s*(?:int|auto)\s+main\s*\(", body) is not None


def main() -> int:
    text = README.read_text(encoding="utf-8")
    blocks = extract_blocks(text)
    failures = []
    for lineno, body in blocks:
        if not body.strip():
            continue
        # main() 定義を持つブロックはそのまま、それ以外はプリアンブルを足す
        src = body if has_main_definition(body) else PRELUDE + body + "\nint main() {}\n"
        with tempfile.TemporaryDirectory() as tmp:
            cpp = Path(tmp) / "block.cpp"
            cpp.write_text(src, encoding="utf-8")
            proc = subprocess.run(
                [CXX, "-std=c++23", "-fsyntax-only",
                 f"-I{ROOT / 'include'}", str(cpp)],
                capture_output=True, text=True, timeout=300,
            )
        if proc.returncode != 0:
            first = next(
                (ln for ln in proc.stderr.splitlines() if " error:" in ln), "")
            failures.append((lineno, first.strip()[:160]))
    print(f"blocks: {len(blocks)}, failures: {len(failures)}")
    for lineno, msg in failures:
        print(f"  README.md:{lineno}: {msg}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())