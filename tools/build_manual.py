"""マニュアルを 1 つの HTML ファイルにする（図・CSS を埋め込む）。AD-6・BZ-16 の build_manual.py と同じ形。

使い方（リポジトリの直下で）:
    python tools/build_manual.py [出力先のフォルダー]

- docs/manual/manual.<言語>.md を読み、@VERSION@ を CMakeLists.txt の版に置き換える
- <!-- PARAMS --> と <!-- PADS --> を、docs/manual の params.tsv・pads.tsv（RN64ManualShots が作る）の表に置き換える
- 最初の「# 」の行を題、次の段落を副題にする
- pandoc で、図と CSS を埋め込んだ HTML にする（既定の出力先は build/manual）。
  pandoc は、環境変数 PANDOC か PATH から探す
"""
import io
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOCS = os.path.join(ROOT, "docs", "manual")
LANGS = {"ja": "RN-64 Manual (日本語).html", "en": "RN-64 Manual (English).html"}
HEAD = {"ja": ("名前", "範囲・選択肢", "初期値"), "en": ("Name", "Range or choices", "Default")}
VARIES = {"ja": "音ごとに違う", "en": "Varies by sound"}


def read(*path):
    return io.open(os.path.join(*path), encoding="utf-8").read()


def version():
    return re.search(r"project\(\s*RN64\s+VERSION\s+([0-9.]+)", read(ROOT, "CMakeLists.txt")).group(1)


def params_table(lang):
    rows = [HEAD[lang], ("---",) * 3] + [tuple(l.split("\t")) for l in read(DOCS, "params.tsv").splitlines() if l]
    # 「>」「*」などが記号として読まれないように
    esc = lambda s: re.sub(r"([\\*_<>|\[\]'])", r"\\\1", s)
    # 初期値が音ごとに違うものは、tsv に「*」と書いてある
    rows = [tuple(VARIES[lang] if c == "*" else c for c in r) for r in rows]
    return "\n".join("| " + " | ".join(r if i < 2 else tuple(map(esc, r))) + " |" for i, r in enumerate(rows))


def pads_table(lang):
    names = [l.split("\t") for l in read(DOCS, "pads.tsv").splitlines() if l]  # 1 行 = パッド 1 つ（ノート、名前）
    head = [("パッド %s" if lang == "ja" else "Pad %s") % "", *("ABCD")]
    lines = ["| " + " | ".join(head) + " |", "|" + "---|" * 5]
    for i in range(16):
        lines.append("| %d | " % (i + 1) + " | ".join("%s: %s" % tuple(names[b * 16 + i]) for b in range(4)) + " |")
    return "\n".join(lines)


def build(lang, out_dir, pandoc):
    src = read(DOCS, "manual." + lang + ".md").replace("@VERSION@", version()).replace("<!-- PARAMS -->", params_table(lang)).replace("<!-- PADS -->", pads_table(lang))
    lines = src.split("\n")
    title = lines[0].lstrip("# ").strip()
    subtitle, _, body = "\n".join(lines[1:]).lstrip("\n").partition("\n\n")
    tmp = os.path.join(out_dir, "manual." + lang + ".tmp.md")
    io.open(tmp, "w", encoding="utf-8").write(body)
    out = os.path.join(out_dir, LANGS[lang])
    cmd = [pandoc, tmp, "--from", "gfm+implicit_figures", "--to", "html5", "--standalone", "--embed-resources",
           "--toc", "--toc-depth", "2", "--resource-path", DOCS, "--css", os.path.join(DOCS, "manual.css"),
           "--metadata", "title=" + title, "--metadata", "subtitle=" + subtitle.strip(), "--metadata", "lang=" + lang,
           "--metadata", "toc-title=" + ("目次" if lang == "ja" else "Contents"), "-o", out]
    subprocess.run(cmd, check=True)
    os.remove(tmp)
    print(out, os.path.getsize(out) // 1024, "KB")


def main():
    pandoc = os.environ.get("PANDOC") or shutil.which("pandoc")
    if not pandoc:
        sys.exit("pandoc not found: install it, or set PANDOC to pandoc.exe")
    out_dir = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, "build", "manual")
    os.makedirs(out_dir, exist_ok=True)
    for lang in LANGS:
        build(lang, out_dir, pandoc)


if __name__ == "__main__":
    main()
