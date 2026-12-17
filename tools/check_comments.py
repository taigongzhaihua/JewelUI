#!/usr/bin/env python3
"""JewelUI 注释规范检查器。

规则见 docs/COMMENT_STYLE.md。默认检查 include/jewel 下的公开头文件；
`--all` 额外检查 src 下的内部头文件与实现文件。

退出码：0 全部通过；1 存在违规；2 用法或内部错误。
"""

from __future__ import annotations

import argparse
import re
import sys
import unicodedata
from dataclasses import dataclass, field
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PUBLIC_ROOT = ROOT / "include" / "jewel"
INTERNAL_ROOT = ROOT / "src"

COLUMN_LIMIT = 100

ALLOWED_TAGS = {
    "file",
    "brief",
    "tparam",
    "param",
    "return",
    "retval",
    "throws",
    "exception",
    "pre",
    "post",
    "note",
    "warning",
    "see",
    "sa",
    "deprecated",
    "todo",
    "par",
    "code",
    "endcode",
    "ref",
    "name",
}

DOC_LINE = re.compile(r"^(\s*)///(?!/)(.*)$")
TRAILING_DOC = re.compile(r"^\s*///<")
TAG = re.compile(r"(?:^|\s)@([A-Za-z]+)")
CJK = re.compile(r"[\u3400-\u4dbf\u4e00-\u9fff\uf900-\ufaff]")

SPECIFIERS = {
    "virtual",
    "inline",
    "static",
    "explicit",
    "constexpr",
    "consteval",
    "constinit",
    "friend",
    "extern",
    "typename",
    "JEWEL_API",
}

NOT_FUNCTIONS = {
    "if",
    "for",
    "while",
    "switch",
    "catch",
    "return",
    "sizeof",
    "alignof",
    "decltype",
    "noexcept",
    "requires",
    "static_assert",
    "assert",
    "defined",
    "template",
}


@dataclass
class Span:
    kind: str
    start: int
    end: int


@dataclass
class Line:
    number: int
    text: str
    code: str
    spans: list[Span] = field(default_factory=list)
    is_doc: bool = False
    doc_text: str = ""


class Scanner:
    """把源码拆成代码与注释，跟踪字符串、字符与原始字符串状态。"""

    def __init__(self) -> None:
        self.mode = "code"
        self.raw_end = ""
        self.quote = ""

    def scan(self, text: str) -> list[Span]:
        spans: list[Span] = []
        index = 0
        length = len(text)
        while index < length:
            char = text[index]
            if self.mode == "code":
                if text.startswith("//", index):
                    spans.append(Span("line", index, length))
                    index = length
                    break
                if text.startswith("/*", index):
                    end = text.find("*/", index + 2)
                    if end == -1:
                        spans.append(Span("block", index, length))
                        self.mode = "block"
                        index = length
                        break
                    spans.append(Span("block", index, end + 2))
                    index = end + 2
                    continue
                raw = self._raw_start(text, index)
                if raw is not None:
                    self.mode = "raw"
                    self.raw_end = raw
                    index += 1
                    continue
                if char == '"':
                    self.mode = "string"
                    self.quote = '"'
                    index += 1
                    continue
                if char == "'":
                    self.mode = "char"
                    self.quote = "'"
                    index += 1
                    continue
                index += 1
                continue
            if self.mode == "line":
                break
            if self.mode == "block":
                end = text.find("*/", index)
                if end == -1:
                    spans.append(Span("block", 0, length))
                    break
                spans.append(Span("block", 0, end + 2))
                self.mode = "code"
                index = end + 2
                continue
            if self.mode == "raw":
                end = text.find(self.raw_end, index)
                if end == -1:
                    break
                self.mode = "code"
                index = end + len(self.raw_end)
                continue
            if self.mode in ("string", "char"):
                if char == "\\":
                    index += 2
                    continue
                if char == self.quote:
                    self.mode = "code"
                index += 1
                continue
        return spans

    @staticmethod
    def _raw_start(text: str, index: int) -> str | None:
        if not text.startswith('R"', index):
            return None
        cursor = index + 2
        limit = cursor + 16
        while cursor < len(text) and cursor < limit:
            char = text[cursor]
            if char == "(":
                return ')' + text[index + 2 : cursor] + '"'
            if char in " \t)":
                return None
            cursor += 1
        return None


def display_width(text: str) -> int:
    width = 0
    for char in text:
        if unicodedata.combining(char):
            continue
        width += 2 if unicodedata.east_asian_width(char) in ("W", "F") else 1
    return width


class Checker:
    def __init__(self) -> None:
        self.errors: list[str] = []
        self.per_file: dict[str, int] = {}
        self.files = 0

    def error(self, path: Path, line: int, message: str) -> None:
        try:
            shown = str(path.relative_to(ROOT))
        except ValueError:
            shown = str(path)
        location = f"{shown}:{line}" if line > 0 else shown
        self.errors.append(f"{location}: {message}")
        self.per_file[shown] = self.per_file.get(shown, 0) + 1

    def check_file(self, path: Path, *, public: bool) -> None:
        self.files += 1
        raw = path.read_bytes()
        if raw.startswith(b"\xef\xbb\xbf"):
            self.error(path, 1, "文件不得带 UTF-8 BOM")
            raw = raw[3:]
        if b"\r" in raw:
            self.error(path, 1, "行尾必须是 LF，不得出现 CR")
        try:
            text = raw.decode("utf-8")
        except UnicodeDecodeError as exc:
            self.error(path, 1, f"不是合法 UTF-8：{exc}")
            return
        if not text.endswith("\n"):
            self.error(path, text.count("\n") + 1, "文件必须以换行结束")

        lines = self._scan(text)
        self._check_layout(path, lines)
        if path.suffix in (".hpp", ".h"):
            self._check_header(path, lines, public=public)
        elif path.suffix == ".cpp":
            self._check_implementation(path, lines)

    def _scan(self, text: str) -> list[Line]:
        scanner = Scanner()
        result: list[Line] = []
        for number, raw_line in enumerate(text.split("\n"), start=1):
            spans = scanner.scan(raw_line)
            code_chars = list(raw_line)
            for span in spans:
                for index in range(span.start, min(span.end, len(code_chars))):
                    code_chars[index] = " "
            code = "".join(code_chars)
            doc_match = DOC_LINE.match(raw_line)
            is_doc = doc_match is not None and not TRAILING_DOC.match(raw_line)
            doc_text = ""
            if doc_match is not None:
                doc_text = doc_match.group(2)
                if doc_text.startswith(" "):
                    doc_text = doc_text[1:]
            result.append(
                Line(
                    number=number,
                    text=raw_line,
                    code=code,
                    spans=spans,
                    is_doc=is_doc,
                    doc_text=doc_text.rstrip(),
                )
            )
        return result

    def _check_layout(self, path: Path, lines: list[Line]) -> None:
        for line in lines:
            if "\t" in line.text:
                self.error(path, line.number, "不得使用制表符")
            if line.text.rstrip() != line.text:
                self.error(path, line.number, "不得有行尾空白")
            for span in line.spans:
                width = display_width(line.text[: span.end])
                if width > COLUMN_LIMIT:
                    self.error(
                        path,
                        line.number,
                        f"注释列宽 {width} 超过 {COLUMN_LIMIT}",
                    )
                    break

    def _blocks(self, lines: list[Line]) -> list[tuple[int, int]]:
        blocks: list[tuple[int, int]] = []
        start = None
        for index, line in enumerate(lines):
            if line.is_doc:
                if start is None:
                    start = index
            elif start is not None:
                blocks.append((start, index))
                start = None
        if start is not None:
            blocks.append((start, len(lines)))
        return blocks

    def _check_header(self, path: Path, lines: list[Line], *, public: bool) -> None:
        blocks = self._blocks(lines)
        file_block = None
        for start, end in blocks:
            content = [lines[index].doc_text.strip() for index in range(start, end)]
            if any(item.startswith("@file") for item in content):
                file_block = (start, end, content)
                break
        if file_block is None:
            self.error(path, 1, "缺少文件头文档块（@file + @brief）")
        else:
            start, end, content = file_block
            if not any(item.startswith("@brief") for item in content):
                self.error(path, lines[start].number, "@file 文档块缺少 @brief")
            if not any(CJK.search(item) for item in content):
                self.error(path, lines[start].number, "@file 文档块必须使用中文")
            if not public and not any("内部接口" in item for item in content):
                self.error(
                    path,
                    lines[start].number,
                    "内部头文件必须在 @file 块标注“内部接口”",
                )

        for start, end in blocks:
            content = [lines[index].doc_text.strip() for index in range(start, end)]
            first = next((item for item in content if item), "")
            if first.startswith("@file"):
                continue
            if first.startswith(("@name", "@{")):
                continue
            if not public:
                continue
            if not first.startswith("@brief"):
                self.error(
                    path,
                    lines[start].number,
                    f"文档块必须以 @brief 开头，实际为“{first[:24]}”",
                )
                continue
            brief = first[len("@brief") :].strip()
            if not brief:
                self.error(path, lines[start].number, "@brief 不得为空")
            elif not CJK.search(brief):
                self.error(path, lines[start].number, "@brief 必须使用中文")
            elif display_width(brief) > COLUMN_LIMIT:
                self.error(path, lines[start].number, "@brief 过长，应保持一句话")

        for line in lines:
            if not line.is_doc:
                continue
            for match in TAG.finditer(line.doc_text):
                if match.group(1) not in ALLOWED_TAGS:
                    self.error(
                        path,
                        line.number,
                        f"未允许的 Doxygen 标签 @{match.group(1)}",
                    )

        self._check_declarations(path, lines, blocks, public=public)
        self._check_members(path, lines, public=public)

    def _check_members(self, path: Path, lines: list[Line], *, public: bool) -> None:
        depths: list[int] = []
        depth = 0
        for line in lines:
            depths.append(depth)
            depth += line.code.count("{") - line.code.count("}")
            if depth < 0:
                depth = 0

        contexts: list[dict[str, object]] = []
        pending: str | None = None
        skip_until = -1
        for index, line in enumerate(lines):
            while contexts and depths[index] < int(contexts[-1]["base"]):
                contexts.pop()
            code = line.code
            stripped = code.strip()
            indent = len(code) - len(code.lstrip(" "))

            if not contexts and pending is not None and "{" in code:
                contexts.append(
                    {
                        "kind": pending,
                        "base": depths[index] + 1,
                        "access": "private" if pending == "class" else "public",
                    }
                )
                pending = None
            if not contexts and indent == 0 and not stripped.startswith(("#", "//")):
                match = re.match(r"^(?:template\s*<.*>\s*)?(?:JEWEL_API\s+)?"
                                 r"(class|struct|enum(?:\s+class)?|union)\b", stripped)
                if match:
                    kind = match.group(1).split()[0]
                    if "{" in code and depths[index] + code.count("{") > depths[index]:
                        contexts.append(
                            {
                                "kind": kind,
                                "base": depths[index] + 1,
                                "access": "private" if kind == "class" else "public",
                            }
                        )
                    else:
                        pending = kind
            if index <= skip_until or not contexts:
                continue
            context = contexts[-1]
            if depths[index] != int(context["base"]):
                continue
            if stripped.startswith(("};", "}")):
                continue
            if stripped in ("public:", "private:", "protected:"):
                context["access"] = stripped[:-1]
                continue
            if indent != 4:
                continue
            if context["kind"] != "enum" and context["access"] != "public":
                continue
            if stripped.startswith(("using ", "class ", "struct ", "enum ", "union ",
                                    "template ", "friend ", "static_assert", "[[")):
                if stripped.startswith(("friend ", "static_assert", "[[")):
                    continue
            if context["kind"] == "enum":
                if "///<" not in line.text and not self._has_doc_before(lines, index):
                    self.error(path, line.number, "枚举值缺少 ///< 注释")
                continue
            if "///<" in line.text:
                continue
            if re.match(r"^[A-Z_][A-Z0-9_]*\(", stripped):
                continue
            if not self._is_member_start(lines, index):
                continue
            if not public and self._top_level_paren(line.code) == -1:
                continue
            if stripped.startswith("template "):
                if not self._has_doc_before(lines, index):
                    self.error(path, line.number, "公开成员缺少文档注释")
                else:
                    self._check_tags(path, lines, index)
                skip_until = self._declaration_end(lines, index)
                continue
            if not self._has_doc_before(lines, index):
                self.error(path, line.number, "公开成员缺少文档注释")
            elif public and not stripped.startswith("using "):
                self._check_tags(path, lines, index)

        for index, line in enumerate(lines):
            code = line.code
            indent = len(code) - len(code.lstrip(" "))
            if indent != 0:
                continue
            if re.match(r"^enum(?:\s+class)?\s+\w+.*\{.*\}.*;", code) and "," in code:
                self.error(
                    path,
                    line.number,
                    "枚举值必须逐个注释：枚举定义需换行并使用 ///<",
                )

    @staticmethod
    def _is_member_start(lines: list[Line], index: int) -> bool:
        cursor = index - 1
        while cursor >= 0:
            text = lines[cursor].text.strip()
            if not text:
                cursor -= 1
                continue
            if lines[cursor].is_doc:
                return True
            code = lines[cursor].code.strip()
            if not code:
                cursor -= 1
                continue
            return code.endswith((";", "{", "}", ":", "]"))
        return True

    def _check_declarations(
        self,
        path: Path,
        lines: list[Line],
        blocks: list[tuple[int, int]],
        *,
        public: bool,
    ) -> None:
        skip_until = -1
        documented_macros: set[str] = set()
        for index, line in enumerate(lines):
            if index <= skip_until:
                continue
            code = line.code
            if not code.strip() or code[0] in " \t":
                continue
            stripped = code.strip()
            if stripped.startswith("#define"):
                if not public:
                    continue
                name = stripped[len("#define") :].strip().split("(")[0].strip()
                if name in documented_macros:
                    continue
                if not self._has_doc_before(lines, index):
                    self.error(path, line.number, "公开宏缺少文档注释")
                else:
                    documented_macros.add(name)
                continue
            if stripped.startswith("#"):
                continue
            if stripped.startswith(("//", "/*", "*", "[[", "namespace ", "namespace{")):
                continue
            if stripped.startswith("using ") and not public:
                continue
            if re.match(r"^[A-Z_][A-Z0-9_]*\(", stripped):
                continue
            if stripped.startswith("template "):
                following = index + 1
                while following < len(lines) and (
                    not lines[following].code.strip()
                    or lines[following].code.strip().startswith("[[")
                    or lines[following].code.strip().startswith("template ")
                ):
                    following += 1
                if following < len(lines) and "::" in lines[following].code.split("(")[0]:
                    continue
                if not self._has_doc_before(lines, index):
                    self.error(path, line.number, "命名空间级声明缺少文档注释")
                else:
                    self._check_tags(path, lines, index)
                skip_until = self._declaration_end(lines, index)
                continue
            is_entity = bool(
                re.match(r"^(class|struct|enum|union)\b", stripped)
                or stripped.startswith("using ")
                or stripped.startswith("JEWEL_API")
                or self._looks_like_function(stripped)
            )
            if not is_entity:
                continue
            if not self._has_doc_before(lines, index):
                self.error(path, line.number, "命名空间级声明缺少文档注释")
                continue
            if stripped.startswith("using ") or not public:
                continue
            self._check_tags(path, lines, index)

    @staticmethod
    def _looks_like_function(stripped: str) -> bool:
        if not re.match(r"^[A-Za-z_][\w:<>,\s\*&]*\b[A-Za-z_]\w*\s*\(", stripped):
            return False
        name = stripped.split("(", 1)[0].split()[-1]
        if "::" in name:
            return False
        return name not in NOT_FUNCTIONS

    @staticmethod
    def _declaration_end(lines: list[Line], index: int) -> int:
        depth = 0
        for cursor in range(index, min(index + 60, len(lines))):
            code = lines[cursor].code
            depth += code.count("(") - code.count(")")
            stripped = code.strip()
            if depth <= 0 and (
                stripped.endswith(";")
                or stripped.endswith("{")
                or stripped.endswith("}")
                or re.search(r"\)\s*(const|noexcept|override|final|->.*)?$", stripped)
            ):
                return cursor
        return index

    def _has_doc_before(self, lines: list[Line], index: int) -> bool:
        cursor = index - 1
        while cursor >= 0:
            text = lines[cursor].text.strip()
            if not text:
                cursor -= 1
                continue
            if lines[cursor].is_doc:
                return True
            code = lines[cursor].code.strip()
            if code.startswith(("[[", "template ", "#")):
                cursor -= 1
                continue
            return False
        return False

    def _check_tags(self, path: Path, lines: list[Line], index: int) -> None:
        block_start = index - 1
        while block_start >= 0:
            if lines[block_start].is_doc:
                break
            text = lines[block_start].text.strip()
            if not text:
                block_start -= 1
                continue
            code = lines[block_start].code.strip()
            if code.startswith("[[") or code.startswith("template "):
                block_start -= 1
                continue
            return
        if block_start < 0:
            return
        doc_end = block_start + 1
        while block_start >= 0 and lines[block_start].is_doc:
            block_start -= 1
        block_start += 1
        if block_start == index:
            return
        doc = "\n".join(lines[pos].doc_text for pos in range(block_start, doc_end))
        declaration = self._declaration(lines, index)
        open_index = self._top_level_paren(declaration)
        if open_index != -1 and "=" in declaration[:open_index]:
            return
        params = self._parameters(declaration)
        tparams = self._template_parameters(lines, index)
        documented = set(re.findall(r"@param(?:\[[^\]]*\])?\s+(\w+)", doc))
        documented_t = set(re.findall(r"@tparam\s+(\w+)", doc))
        if params is not None and params:
            missing = [name for name in params if name not in documented]
            if missing:
                self.error(
                    path,
                    lines[index].number,
                    f"@param 缺少：{', '.join(missing)}",
                )
            if documented:
                unknown = [name for name in documented if name not in params]
                if unknown:
                    self.error(
                        path,
                        lines[index].number,
                        f"@param 名称不在声明中：{', '.join(sorted(unknown))}",
                    )
        if tparams:
            missing = [name for name in tparams if name not in documented_t]
            if missing:
                self.error(
                    path,
                    lines[index].number,
                    f"@tparam 缺少：{', '.join(missing)}",
                )
        if (
            self._needs_return(declaration)
            and "@return" not in doc
            and "@retval" not in doc
        ):
            self.error(path, lines[index].number, "非 void 函数缺少 @return")

    @staticmethod
    def _declaration(lines: list[Line], index: int) -> str:
        collected: list[str] = []
        depth = 0
        for cursor in range(index, min(index + 60, len(lines))):
            code = lines[cursor].code
            collected.append(code)
            depth += code.count("(") - code.count(")")
            stripped = code.strip()
            if depth <= 0 and (
                stripped.endswith(";")
                or stripped.endswith("{")
                or stripped.endswith("}")
                or re.search(r"\)\s*(const|noexcept|override|final|->.*)?$", stripped)
            ):
                break
        return "\n".join(collected)

    @staticmethod
    def _top_level_paren(signature: str) -> int:
        angle = 0
        for index, char in enumerate(signature):
            if char == "<":
                angle += 1
            elif char == ">":
                angle = max(0, angle - 1)
            elif char == "(" and angle == 0:
                return index
        return -1

    @staticmethod
    def _parameters(signature: str) -> list[str] | None:
        signature = re.sub(r"/\*.*?\*/", " ", signature, flags=re.S)
        open_index = Checker._top_level_paren(signature)
        if open_index == -1:
            return None
        words = signature[:open_index].split()
        name = words[-1] if words else ""
        if name in NOT_FUNCTIONS or "operator" in name:
            return None
        depth = 0
        params: list[str] = []
        current: list[str] = []
        for char in signature[open_index:]:
            if char == "(":
                depth += 1
                if depth == 1:
                    continue
            elif char == ")":
                depth -= 1
                if depth == 0:
                    params.append("".join(current))
                    break
            if depth >= 1:
                if char == "," and depth == 1:
                    params.append("".join(current))
                    current = []
                else:
                    current.append(char)
        names: list[str] = []
        for param in params:
            param = param.strip()
            if not param or param == "void":
                continue
            param = re.sub(r"\[\[.*?\]\]", " ", param)
            param = re.sub(r"=.*$", "", param, flags=re.S).strip()
            if re.search(r"[&*]\s*$|::\s*\w+$", param):
                continue
            pointer = re.search(r"\(\s*[*&]\s*(\w+)\s*\)", param)
            if pointer:
                names.append(pointer.group(1))
                continue
            tokens = re.findall(r"[A-Za-z_]\w*", param)
            if tokens:
                names.append(tokens[-1])
        return names

    @staticmethod
    def _template_parameters(lines: list[Line], index: int) -> list[str]:
        text = lines[index].code.strip()
        if not text.startswith("template"):
            text = ""
            for cursor in range(index - 1, max(index - 6, -1), -1):
                code = lines[cursor].code.strip()
                if not code:
                    continue
                if code.startswith("template"):
                    text = code
                break
        open_index = text.find("<")
        close_index = text.rfind(">")
        if open_index == -1 or close_index == -1:
            return []
        names: list[str] = []
        for part in text[open_index + 1 : close_index].split(","):
            tokens = re.findall(r"[A-Za-z_]\w*", part)
            if tokens:
                names.append(tokens[-1])
        return names

    @staticmethod
    def _needs_return(declaration: str) -> bool:
        text = " ".join(declaration.split())
        open_index = Checker._top_level_paren(text)
        if open_index == -1:
            return False
        prefix = text[:open_index]
        if "friend" in prefix.split():
            return False
        prefix = re.sub(r"^template\s*<[^>]*>\s*", "", prefix)
        if "requires" in prefix:
            prefix = prefix.split("requires")[0]
        words = prefix.split()
        while words and (words[0] in SPECIFIERS or words[0].startswith("[[")):
            words.pop(0)
        if not words:
            return False
        name = words[-1]
        if name.startswith("~") or "operator" in name:
            return False
        return_type = " ".join(words[:-1])
        if not return_type:
            return False
        return return_type != "void"

    def _check_implementation(self, path: Path, lines: list[Line]) -> None:
        for line in lines:
            if line.is_doc:
                self.error(
                    path,
                    line.number,
                    ".cpp 必须使用 //，不得使用 Doxygen 文档注释 ///",
                )


def collect_files(
    include_internal: bool, explicit: list[str]
) -> list[tuple[Path, bool]]:
    if explicit:
        return [
            (ROOT / item, item.replace("\\", "/").startswith("include/"))
            for item in explicit
        ]
    files: list[tuple[Path, bool]] = []
    for path in sorted(PUBLIC_ROOT.rglob("*")):
        if path.suffix in (".hpp", ".h"):
            files.append((path, True))
    if include_internal:
        for path in sorted(INTERNAL_ROOT.rglob("*")):
            if path.suffix in (".hpp", ".h", ".cpp"):
                files.append((path, False))
    return files


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="检查 JewelUI 注释规范")
    parser.add_argument(
        "--all", action="store_true", help="同时检查 src 内部头文件与实现"
    )
    parser.add_argument("--files", nargs="+", default=[], help="只检查指定文件")
    parser.add_argument("--max-report", type=int, default=200, help="最多报告多少条")
    parser.add_argument(
        "--summary", action="store_true", help="只按文件汇总问题数量"
    )
    args = parser.parse_args(argv)

    checker = Checker()
    files = collect_files(args.all, args.files)
    if not files:
        print("没有可检查的文件", file=sys.stderr)
        return 2
    for path, public in files:
        if not path.exists():
            print(f"文件不存在：{path}", file=sys.stderr)
            return 2
        checker.check_file(path, public=public)

    if checker.errors:
        if args.summary:
            for name, count in sorted(checker.per_file.items()):
                print(f"{count:5d} {name}")
            print(f"\n{len(checker.per_file)} 个文件有注释规范问题")
            return 1
        for message in checker.errors[: args.max_report]:
            print(message)
        if len(checker.errors) > args.max_report:
            print(f"... 其余 {len(checker.errors) - args.max_report} 条省略")
        print(f"\n{len(checker.errors)} 条注释规范问题，{checker.files} 个文件")
        return 1
    print(f"注释规范检查通过：{checker.files} 个文件")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
