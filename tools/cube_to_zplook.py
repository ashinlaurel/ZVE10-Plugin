#!/usr/bin/env python3
"""Turn .cube files into one .zplook filter set for the camera.

    uv run --with torch,numpy,pillow python tools/cube_to_zplook.py "My filters.zplook" a.cube b.cube

Each filter's colour difference from its .cube is stored in the set, and the File Share
page shows it. Add the file on that page: Filters > Sets & add > Add filters. (That page
can also convert .cube files itself; this is for doing many at once on a computer.)
Black and white films are recognised by their colours. The .cube files must expect
normal (sRGB) pictures; use --input-space for others.
"""
import argparse
import concurrent.futures as cf
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import pack_zplook

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent


def cut(text: str, size: int) -> str:
    return text.encode("utf-8")[:size].decode("utf-8", "ignore").strip()


def is_gray(cube: Path) -> bool:
    rows = [ln.split() for ln in cube.read_text(encoding="utf-8", errors="replace").splitlines()
            if re.match(r"\s*[-+.\d]", ln)]
    rows = [[float(v) for v in r] for r in rows if len(r) == 3]
    return bool(rows) and max(max(r) - min(r) for r in rows) < 0.02


def convert(cube: Path, out: Path, name: str, space: str) -> str:
    r = subprocess.run([sys.executable, str(HERE / "train_zve10_look.py"), "--cube", str(cube.resolve()),
                        "--input-space", space, "--name", name, "--out", str(out)],
                       cwd=ROOT, capture_output=True, text=True, env={**os.environ, "OMP_NUM_THREADS": "2"})
    return "" if r.returncode == 0 and out.exists() else (r.stderr or r.stdout)[-600:]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("out", type=Path)
    ap.add_argument("cubes", type=Path, nargs="+")
    ap.add_argument("--input-space", choices=["srgb", "slog3", "vlog", "linear"], default="srgb")
    a = ap.parse_args()
    if a.out.suffix.lower() != ".zplook":
        ap.error("the first file is the set to make and must end in .zplook")
    if len(a.cubes) > pack_zplook.ZPLOOK_MAX_LOOKS:
        ap.error(f"a set holds at most {pack_zplook.ZPLOOK_MAX_LOOKS} filters")

    items, seen = [], set()
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) // 2)) as pool:
        jobs = {}
        for i, cube in enumerate(a.cubes):
            title = cut(re.sub(r"[_\s]+", " ", cube.stem), 63) or f"Filter {i + 1}"
            title = title.title() if title.islower() else title
            tail = "-bw" if is_gray(cube) else ""
            slug = re.sub(r"[^a-z0-9]+", "-", title.lower()).strip("-") or f"filter-{i + 1}"
            lid = slug[: 31 - len(tail)].strip("-") + tail
            if lid in seen:
                ap.error(f"two files would get the same name: {lid}")
            seen.add(lid)
            js = Path(tmp) / f"{i}.json"
            items.append({"json": str(js), "id": lid, "name": title, "short": cut(title.replace(" ", ""), 7)})
            jobs[pool.submit(convert, cube, js, title, a.input_space)] = title
        for job in cf.as_completed(jobs):
            err = job.result()
            print(f"{'FAILED' if err else 'ok':6} {jobs[job]}", flush=True)
            if err:
                print(err)
                return 1
        blob = pack_zplook.pack_zplook_bundle(items)
        a.out.write_bytes(blob)
        for it in items:
            m = json.loads(Path(it["json"]).read_text(encoding="utf-8"))["metrics"]
            print(f"  {m['quantized_mean_delta_e00']:.1f} from the .cube  {it['name']}")
    print(f"{a.out}: {len(items)} filters, {len(blob)} bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
