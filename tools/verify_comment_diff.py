#!/usr/bin/env python3
"""确认改动只涉及注释。

把工作区文件与 Git 基线中的同名文件都去掉注释与空白，比较剩余的代码签名。
签名一致说明只改了注释；不一致说明代码 token 发生了变化。

用法：
  python3 tools/verify_comment_diff.py                 # 检查 git diff 中的源文件
  python3 tools/verify_comment_diff.py --base HEAD~1
  python3 tools/verify_comment_diff.py include/jewel/core/object.hpp ...
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SUFFIXES = (".hpp", ".h", ".cpp", ".inl")


def strip_comments(text: str) -> str:
    result: list[str] = []
    index = 0
    length = len(text)
    mode = "code"
    quote = ""
    raw_end = ""
    while index < length:
        char = text[index]
        if mode == "code":
            if text.startswith("//", index):
                newline = text.find("\n", index)
                if newline == -1:
                    break
                index = newline
                continue
            if text.startswith("/*", index):
                end = text.find("*/", index + 2)
                if end == -1:
                    break
                index = end + 2
                continue
            raw = _raw_start(text, index)
            if raw is not None:
                end = text.find(raw, index + 2)
                if end == -1:
                    result.append(text[index:])
                    break
                end += len(raw)
                result.append(text[index:end])
                index = end
                continue
            if char == '"':
                mode = "string"
                quote = '"'
            elif char == "'":
                mode = "char"
                quote = "'"
            result.append(char)
            index += 1
            continue
        if mode in ("string", "char"):
            result.append(char)
            if char == "\\" and index + 1 < length:
                result.append(text[index + 1])
                index += 2
                continue
            if char == quote:
                mode = "code"
            index += 1
            continue
        if mode == "raw":
            result.append(text[index:])
            break
    return "".join(result)


def _raw_start(text: str, index: int) -> str | None:
    if not text.startswith('R"', index):
        return None
    cursor = index + 2
    while cursor < len(text) and cursor < index + 18:
        char = text[cursor]
        if char == "(":
            return ")" + text[index + 2 : cursor] + '"'
        if char in " \t)":
            return None
        cursor += 1
    return None


def signature(text: str) -> str:
    code = strip_comments(text)
    output: list[str] = []
    index = 0
    length = len(code)
    quote = ""
    while index < length:
        char = code[index]
        if quote:
            output.append(char)
            if char == "\\" and index + 1 < length:
                output.append(code[index + 1])
                index += 2
                continue
            if char == quote:
                quote = ""
            index += 1
            continue
        if char in "\"'":
            quote = char
            output.append(char)
        elif not char.isspace():
            output.append(char)
        index += 1
    return "".join(output)


def changed_files(base: str, explicit: list[str]) -> list[str]:
    if explicit:
        return explicit
    try:
        result = subprocess.run(
            ["git", "-C", str(ROOT), "--no-pager", "diff", "--name-only", base, "--"],
            check=True,
            capture_output=True,
            text=True,
            encoding="utf-8",
        )
    except subprocess.CalledProcessError as exc:
        print(f"git diff 失败：{exc.stderr.strip()}", file=sys.stderr)
        raise SystemExit(2)
    return [
        line.strip()
        for line in result.stdout.splitlines()
        if line.strip().endswith(SUFFIXES)
    ]


def baseline_text(path: str, base: str) -> str | None:
    result = subprocess.run(
        ["git", "-C", str(ROOT), "--no-pager", "show", f"{base}:{path.replace(chr(92), '/')}"],
        capture_output=True,
    )
    if result.returncode != 0:
        return None
    return result.stdout.decode("utf-8")


def first_difference(left: str, right: str) -> int:
    for index, (a, b) in enumerate(zip(left, right)):
        if a != b:
            return index
    return min(len(left), len(right))


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="确认改动只涉及注释")
    parser.add_argument("--base", default="HEAD", help="Git 基线，默认 HEAD")
    parser.add_argument("files", nargs="*", help="只检查指定文件")
    args = parser.parse_args(argv)

    failures = 0
    checked = 0
    for name in changed_files(args.base, args.files):
        path = ROOT / name
        if not path.exists():
            continue
        if not name.endswith(SUFFIXES):
            continue
        before = baseline_text(name, args.base)
        checked += 1
        if before is None:
            print(f"{name}: 基线中不存在，按新增文件跳过")
            continue
        after = path.read_text(encoding="utf-8")
        old_signature = signature(before)
        new_signature = signature(after)
        if old_signature == new_signature:
            continue
        failures += 1
        offset = first_difference(old_signature, new_signature)
        context = old_signature[max(0, offset - 40) : offset + 40]
        print(f"{name}: 代码 token 发生变化，首个差异附近：{context!r}")

    if failures:
        print(f"\n{failures} 个文件在改注释的同时修改了代码，共检查 {checked} 个文件")
        return 1
    print(f"仅注释改动：{checked} 个文件")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
