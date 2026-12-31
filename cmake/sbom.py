"""產生 sbom.cdx.json 與 licenses 資料夾，或以 --check 核對。

建置時對輸出目錄執行一次，打包時對套件目錄再執行一次。
新增 DLL 時，在 components.json 加一筆，並把授權原文放進 resources/licenses。
"""
import argparse
import hashlib
import json
import pathlib
import re
import shutil
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
TEXTS = ROOT / "resources/licenses"
PREFIX = "mingw-w64-ucrt-x86_64-"
SOURCES = "https://repo.msys2.org/mingw/sources"
TITLE = "BMC Manager - third-party components"


def table():
    return json.loads((ROOT / "cmake/components.json").read_text("utf-8"))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def packages(bin_dir):
    """讀取 bin 所屬安裝（MSYS2 或 Git for Windows）的套件版本。"""
    root = bin_dir.parent.parent
    listing = root / "etc/package-versions.txt"
    if listing.exists():
        lines = [x.split() for x in listing.read_text("utf-8").splitlines()]
        return {x[0]: x[1] for x in lines if len(x) == 2}
    found = {}
    local = root / "var/lib/pacman/local"
    for entry in local.glob(PREFIX + "*") if local.exists() else ():
        name, version, release = entry.name.rsplit("-", 2)
        found[name] = f"{version}-{release}"
    return found


def package(item, folder, origins):
    """回傳（套件名稱、完整版本）。檔案內容須與安裝中的檔案相同，才採用該安裝的版本。"""
    files = [f for f in item.get("files", []) if (folder / f).exists()]
    for bin_dir, known in origins:
        same = all(
            any((bin_dir / n).exists() and sha(bin_dir / n) == sha(folder / f)
                for n in (f, item.get("alias", {}).get(f, f)))
            for f in files)
        if not same:
            continue
        for name in item.get("packages", []):
            if PREFIX + name in known:
                return PREFIX + name, known[PREFIX + name]
    return None, None


def header_version(item, args):
    if item["name"] == "LVGL":
        text = (args.lvgl / "include/lvgl/lv_version.h").read_text("utf-8")
        parts = [re.search(rf"LVGL_VERSION_{p}\s+(\d+)", text) for p in ("MAJOR", "MINOR", "PATCH")]
    else:
        text = (args.cjson / "cJSON.h").read_text("utf-8")
        parts = [re.search(rf"CJSON_VERSION_{p}\s+(\d+)", text) for p in ("MAJOR", "MINOR", "PATCH")]
    return ".".join(p.group(1) for p in parts)


def included(item, folder):
    if item.get("use") == "built-in":
        return True
    if item.get("use") == "windows" and any(folder.glob("*.exe")):
        return True
    return any((folder / f).exists() for f in item.get("files", []))


def describe(folder, name, kind="file"):
    return {"type": kind, "name": name,
            "hashes": [{"alg": "SHA-256", "content": sha(folder / name)}]}


def programs(folder, items):
    third = {f.lower() for i in items for f in i.get("files", [])}
    found = [f.name for f in folder.glob("*.exe") if f.name.lower() not in third]
    return sorted(found) or [n for n in ("manager",) if (folder / n).is_file()]


def generate(args):
    folder = args.folder
    origins = [(b, packages(b)) for b in args.bin if b.is_dir()]
    items = table()
    components, notice = [], []
    for item in items:
        if not included(item, folder):
            continue
        full = None
        entry = {"type": "library", "name": item["name"], "bom-ref": item["name"]}
        if item["name"] in ("LVGL", "cJSON"):
            entry["version"] = header_version(item, args)
        elif "packages" in item:
            name, full = package(item, folder, origins)
            if full:
                entry["version"] = full.rsplit("-", 1)[0]
                entry["properties"] = [{"name": "bmc:package", "value": f"{name} {full}"}]
            else:
                print(f"warning: no package version found for {item['name']}", file=sys.stderr)
        elif "version" in item:
            entry["version"] = item["version"]
        entry["licenses"] = [{"expression": item["licenses"]}]
        entry["externalReferences"] = [{"type": "website", "url": item["url"]}]
        lines = [f"{item['name']} {entry.get('version', '')}".rstrip(),
                 f"  License: {item['licenses']}",
                 f"  Text:    licenses/{item['name']}/",
                 f"  Website: {item['url']}"]
        if "source" in item and full:
            url = f"{SOURCES}/{item['source']}-{full}.src.tar.zst"
            entry["externalReferences"].append({"type": "distribution", "url": url})
            lines.append(f"  Source:  {url}")
        files = [f for f in item.get("files", []) if (folder / f).exists()]
        if files:
            entry["components"] = [describe(folder, f) for f in files]
            lines.append(f"  Files:   {', '.join(files)}")
        if "note" in item:
            entry["description"] = item["note"]
            lines.append(f"  Note:    {item['note']}")
        components.append(entry)
        notice.append("\n".join(lines))
    own = [dict(describe(folder, n, "application"), version=args.version) for n in programs(folder, items)]
    bom = {"bomFormat": "CycloneDX", "specVersion": "1.5", "version": 1,
           "metadata": {"component": {"type": "application", "name": "BMC Manager", "version": args.version}},
           "components": components + own}

    target = folder / "licenses"
    if (target / "THIRD-PARTY.txt").exists():
        shutil.rmtree(target)  # 只清除先前由本程式產生的資料夾
    for entry in components:
        shutil.copytree(TEXTS / entry["name"], target / entry["name"], dirs_exist_ok=True)
    head = f"""{TITLE}

本檔列出隨附的第三方元件、授權與原始碼位置。授權原文在各元件的資料夾。

This package includes the components below. Each keeps its own license, and the
full text is in the folder named after it.

LGPL libraries (libidn2, libunistring, libintl, libiconv) are unmodified and
ship as separate DLL files. You may replace them with a compatible version. The
Source line is the address of the matching source archive, which holds the
original source and the build script.

"""
    (target / "THIRD-PARTY.txt").write_text(head + "\n\n".join(notice) + "\n", "utf-8", newline="\n")
    (folder / "sbom.cdx.json").write_text(json.dumps(bom, indent=2) + "\n", "utf-8", newline="\n")
    print(f"sbom: {len(components)} components, {len(own)} programs")


def check(folder):
    """回傳問題清單，空的表示通過。"""
    problems = []
    try:
        bom = json.loads((folder / "sbom.cdx.json").read_text("utf-8"))
    except (OSError, ValueError) as e:
        return [f"sbom.cdx.json: {e}"]
    listed = {}
    for entry in bom["components"]:
        for f in [entry, *entry.get("components", [])]:
            for h in f.get("hashes", []):
                listed[f["name"]] = h["content"]
        if entry["type"] != "library":
            continue
        name = entry["name"]
        if not entry.get("licenses"):
            problems.append(f"{name}: no license in the SBOM")
        if entry.get("components") and not entry.get("version"):
            problems.append(f"{name}: no version in the SBOM")
        texts = folder / "licenses" / name
        if not texts.is_dir() or not any(f.stat().st_size for f in texts.iterdir()):
            problems.append(f"{name}: license text is missing")
    for name, value in listed.items():
        if not (folder / name).is_file():
            problems.append(f"{name}: listed but not present")
        elif sha(folder / name) != value:
            problems.append(f"{name}: SHA-256 differs")
    for f in sorted(folder.iterdir()):
        if f.suffix.lower() in (".dll", ".exe") and f.name not in listed:
            problems.append(f"{f.name}: not in the SBOM, add it to cmake/components.json")
    if not (folder / "licenses/THIRD-PARTY.txt").is_file():
        problems.append("licenses/THIRD-PARTY.txt is missing")
    known = {e["name"] for e in bom["components"]}
    if (folder / "licenses").is_dir():
        problems += [f"licenses/{d.name}: component is not in the package"
                     for d in sorted((folder / "licenses").iterdir()) if d.is_dir() and d.name not in known]
    return problems


def main():
    p = argparse.ArgumentParser()
    p.add_argument("folder", type=pathlib.Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--version", default="")
    p.add_argument("--lvgl", type=pathlib.Path)
    p.add_argument("--cjson", type=pathlib.Path)
    p.add_argument("--bin", type=pathlib.Path, action="append", default=[])
    args = p.parse_args()
    if args.check:
        problems = check(args.folder)
        print("\n".join(problems) or "SBOM and licenses OK")
        return bool(problems)
    if not (args.version and args.lvgl and args.cjson):
        p.error("--version, --lvgl and --cjson are required")
    generate(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
