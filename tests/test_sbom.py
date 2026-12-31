"""核對建置目錄的 SBOM 與授權，並確認缺漏時會報錯。參數與 cmake/sbom.py 相同。"""
import json
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "cmake"))
sys.dont_write_bytecode = True
import sbom  # noqa: E402

folder = pathlib.Path(sys.argv[1])
options = sys.argv[2:]

problems = sbom.check(folder)
assert not problems, problems

# 對照表與授權原文互相對應，沒有遺漏或多餘
items = sbom.table()
names = [i["name"] for i in items]
assert len(names) == len(set(names))
assert {d.name for d in sbom.TEXTS.iterdir()} == set(names)
for item in items:
    assert item["licenses"] and item["url"].startswith("https://"), item
    assert all(f.stat().st_size > 60 for f in (sbom.TEXTS / item["name"]).iterdir()), item["name"]
owned = [f for i in items for f in i.get("files", [])]
assert len(owned) == len(set(owned))


def run(target, *extra):
    done = subprocess.run([sys.executable, str(ROOT / "cmake/sbom.py"), str(target), *extra],
                          stdin=subprocess.DEVNULL, capture_output=True, text=True,
                          encoding="utf-8", errors="replace", cwd=ROOT, timeout=30)
    return done.returncode, done.stdout + done.stderr


with tempfile.TemporaryDirectory() as temp:
    # 模擬 Git for Windows 的目錄與套件清單
    home = pathlib.Path(temp) / "home"
    bin_dir = home / "ucrt64/bin"
    package = pathlib.Path(temp) / "package"
    for d in (bin_dir, home / "etc", package):
        d.mkdir(parents=True)
    for d in (bin_dir, package):
        (d / "libidn2-0.dll").write_bytes(b"idn")
    (package / "manager.exe").write_bytes(b"program")
    versions = {"libidn2": "2.3.8-5", "crt": "14-1", "libgcc": "16.2.0-9", "libwinpthread": "14-1"}
    (home / "etc/package-versions.txt").write_text(
        "".join(f"{sbom.PREFIX}{n} {v}\n" for n, v in versions.items()), "utf-8")
    base = options[:options.index("--bin")] if "--bin" in options else options

    def build():
        code, text = run(package, *base, "--bin", str(bin_dir))
        assert code == 0, text

    def fails(expected):
        code, text = run(package, "--check")
        assert code == 1 and expected in text, text

    build()
    code, text = run(package, "--check")
    assert code == 0, text
    bom = json.loads((package / "sbom.cdx.json").read_text("utf-8"))
    idn = next(c for c in bom["components"] if c["name"] == "libidn2")
    assert idn["version"] == "2.3.8" and idn["components"][0]["name"] == "libidn2-0.dll"
    assert any(r["url"].endswith("mingw-w64-libidn2-2.3.8-5.src.tar.zst") for r in idn["externalReferences"])
    assert not any(c["name"] == "libpsl" for c in bom["components"])
    assert not (package / "licenses/libpsl").exists()

    # 未登錄的 DLL
    (package / "unknown.dll").write_bytes(b"x")
    build()
    fails("unknown.dll: not in the SBOM")
    (package / "unknown.dll").unlink()
    # 產生後被換掉的檔案
    (package / "manager.exe").write_bytes(b"changed")
    fails("manager.exe: SHA-256 differs")
    build()
    # 缺少授權原文
    for f in (package / "licenses/libidn2").iterdir():
        f.unlink()
    fails("libidn2: license text is missing")
    # 內容與安裝不同的 DLL 不能沿用安裝的版本
    (package / "libidn2-0.dll").write_bytes(b"other build")
    build()
    fails("libidn2: no version")

print("sbom tests passed")
