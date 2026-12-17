"""从公开头文件的 Doxygen XML 生成按类型、枚举和命名空间组织的中文 Markdown。"""

from collections import defaultdict
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT.parent / "JewelUI-build" / "api"
XML = BUILD / "xml"
OUTPUT = BUILD / "markdown"
LABELS = {
    "param": "参数", "templateparam": "模板参数", "exception": "异常",
    "return": "返回", "retval": "返回值", "note": "注意", "warning": "警告",
    "pre": "前置条件", "post": "后置条件", "see": "另见",
}


def text(node):
    return "".join(node.itertext()).strip() if node is not None else ""


def render(node):
    if node is None:
        return ""
    if node.tag == "programlisting":
        for space in node.iter("sp"):
            space.text = " "
        lines = ["".join(line.itertext()) for line in node.findall("codeline")]
        return "\n\n```cpp\n" + "\n".join(lines) + "\n```\n\n"
    if node.tag == "parameterlist":
        rows = []
        for item in node.findall("parameteritem"):
            names = ", ".join(text(n) for n in item.findall("parameternamelist/parametername"))
            desc = render(item.find("parameterdescription")).strip()
            rows.append(f"- `{names}`：{desc}")
        return f"\n\n**{LABELS[node.get('kind')]}**\n\n" + "\n".join(rows) + "\n\n"
    if node.tag == "simplesect":
        label = node.findtext("title") or LABELS[node.get("kind")]
        body = "\n\n".join(render(p).strip() for p in node.findall("para"))
        return f"\n\n**{label}**：{body}\n\n"
    if node.tag in ("computeroutput", "ref"):
        return f"`{text(node)}`"
    if node.tag == "itemizedlist":
        return "\n\n" + "\n".join("- " + render(i).strip() for i in node) + "\n\n"
    if node.tag in ("lsquo", "rsquo"):
        return "‘" if node.tag == "lsquo" else "’"
    value = (node.text or "") + "".join(render(child) + (child.tail or "") for child in node)
    return value.strip() + "\n\n" if node.tag == "para" else value


def description(node):
    parts = [render(node.find(tag)) for tag in ("briefdescription", "detaileddescription")]
    doc = "\n\n".join(p.strip() for p in parts if p.strip())
    return re.sub(r"\n{3,}", "\n\n", re.sub(r" +\n", "\n", doc))


def template(node):
    params = []
    for param in node.findall("templateparamlist/param"):
        value = text(param.find("type"))
        if param.findtext("declname"):
            value += " " + param.findtext("declname")
        if param.find("defval") is not None:
            value += " = " + text(param.find("defval"))
        params.append(value)
    return "template <" + ", ".join(params) + ">\n" if params else ""


def signature(member):
    name = member.findtext("name")
    if member.get("kind") == "typedef":
        return template(member) + f"using {name} = {text(member.find('type'))};"
    parts = [k for k in ("static", "explicit", "constexpr") if member.get(k) == "yes"]
    if member.get("virt") in ("virtual", "pure-virtual"):
        parts.append("virtual")
    parts.extend([text(member.find("type")), name + text(member.find("argsstring"))])
    if member.get("kind") == "variable" and member.get("static") != "yes":
        parts.append(text(member.find("initializer")))
    return template(member) + " ".join(filter(None, parts)) + ";"


def members(compound):
    location = compound.find("location")
    for member in compound.findall("sectiondef/memberdef"):
        if member.get("prot") not in ("public", "protected"):
            continue
        # Doxygen 1.14 会把主模板独有的成员也列入显式特化，例如 Result<void>::valueOr。
        if "<" in compound.findtext("compoundname") and location.get("bodystart"):
            line = int(member.find("location").get("line"))
            if not int(location.get("bodystart")) <= line <= int(location.get("bodyend")):
                continue
        yield member


def page(node, name, pages):
    result = [f"# `{name}`", "[返回类型索引](README.md)", description(node)]
    if node.get("kind") != "namespace":
        result.insert(2, f"头文件：`#include <{node.find('location').get('file')}>`")
    if template(node):
        result.insert(3, f"模板：`{template(node).strip()}`")
    if node.get("kind") == "concept":
        result.append("```cpp\n" + text(node.find("initializer")) + "\n```")
    for base in node.findall("basecompoundref"):
        ref = base.get("refid")
        link = f"[`{text(base)}`]({ref}.md)" if ref in pages else f"`{text(base)}`"
        result.append("基类：" + link)
    for value in node.findall("enumvalue"):
        result.append(f"- `{value.findtext('name')}{text(value.find('initializer'))}`：{description(value)}")
    for member in members(node):
        title = member.findtext("name")
        if member.get("kind") == "enum":
            result.append(f"- [{title}]({member.get('id')}.md)")
            continue
        access = "受保护 · " if member.get("prot") == "protected" else ""
        result.extend([f"## {access}`{title}`", f"```cpp\n{signature(member)}\n```",
                       description(member)])
    return "\n\n".join(filter(None, result)) + "\n"


def main():
    subprocess.run(["doxygen", "docs/api/Doxyfile"], cwd=ROOT, check=True)
    pages = {}
    for entry in ET.parse(XML / "index.xml").getroot():
        if entry.get("kind") not in {"class", "struct", "concept", "namespace"}:
            continue
        ref = entry.get("refid")
        node = ET.parse(XML / f"{ref}.xml").find("compounddef")
        name = node.findtext("compoundname")
        if name.split("::")[0] != "jewel" or node.get("prot", "public") != "public":
            continue
        pages[ref] = (name, node)
        for member in members(node):
            if member.get("kind") == "enum":
                pages[member.get("id")] = (name + "::" + member.findtext("name"), member)

    OUTPUT.mkdir(parents=True, exist_ok=True)
    groups = defaultdict(list)
    for ref, (name, node) in pages.items():
        path = node.find("location").get("file")
        group = "命名空间" if node.get("kind") == "namespace" else path.rsplit("/", 1)[0]
        groups[group].append(f"- [`{name}`]({ref}.md)")
        (OUTPUT / f"{ref}.md").write_text(page(node, name, pages), encoding="utf-8")
    index = ["# JewelUI API 参考", "按头文件目录查找类型。自由函数和别名见命名空间页。"]
    for group, links in sorted(groups.items()):
        index.extend([f"## {group}", "\n".join(sorted(links))])
    (OUTPUT / "README.md").write_text("\n\n".join(index) + "\n", encoding="utf-8")
    print(f"已生成 {len(pages)} 个参考页：{OUTPUT}")


if __name__ == "__main__":
    main()
