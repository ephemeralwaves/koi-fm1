#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The demo site (GitHub Pages, branch gh-pages) into build/site, from the browser version: first  sh tools/build.sh --web"""
import shutil, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
emu, out = root / "app/build/emu", root / "build/site"
if not (emu / "app.wasm").exists():
    sys.exit("no browser version yet: run  sh tools/build.sh --web")
shutil.rmtree(out, ignore_errors=True)
shutil.copytree(emu, out / "play", ignore=shutil.ignore_patterns("o2", "web", "*.o"))
shutil.copytree(root / "app/build/fonts", out / "fonts")
shutil.copytree(root / "app/web/words", out / "words")
for f in (root / "tools/demo").iterdir():
    shutil.copy(f, out / f.name)
shutil.copy(root / "docs/koi.mp4", out / "koi.mp4")
shutil.copy(root / "LICENSE", out / "LICENSE")
(out / ".nojekyll").touch()
page = out / "play/index.html"                       # (the panel's page, with a way back to the front page)
t = page.read_text(encoding="utf8")
head = "<header>\n  <h1>KOI</h1>\n"
if t.count(head) != 1:
    sys.exit("play/index.html: its header has changed")
icon = next(x for x in (out / "index.html").read_text(encoding="utf8").splitlines() if x.startswith('<link rel="icon"'))
t = t.replace("</title>\n", "</title>\n" + icon + "\n", 1)
page.write_text(t.replace(head, head + '  <p><a href="../">About KOI</a></p>\n'), encoding="utf8", newline="\n")
print(f"{out}: {sum(f.stat().st_size for f in out.rglob('*') if f.is_file()) / 1e6:.1f} MB")
