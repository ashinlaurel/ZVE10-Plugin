#!/usr/bin/env python3
"""Turn the scripts in web/ into static C strings.

    web/looks.js -> include/zvp_share_looks.h
    web/cube.js  -> include/zvp_share_cube.h (with the camera constants it needs)

Run after editing a script. `--check` only reports whether the headers are current;
`--print cube` prints the finished script.
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent


def camera_constants() -> str:
    d = json.loads((ROOT / "docs" / "zve10_calibrated_response.json").read_text(encoding="utf-8"))
    r, c = d["stock_reference"], d["channel_models"]["coef_8"]
    k = {
        "start": r["ec_seg_start"], "width": r["ec_seg_width"],
        "exps0": r["ec_sub0_exps"], "exps1": r["ec_sub1_exps"], "y0": r["ec_sub0_y96"], "y1": r["ec_sub1_y96"],
        "coef": r["coef8_6500k"], "den": [c["measured_cross_denom_cb2cr"], c["measured_cross_denom_cr2cb"]],
        "t": d["channel_models"]["matrix_3x3"]["space_transform_t"],
        "fwd": r["lut3d_nl_fwd_129"], "inv": r["lut3d_nl_inv_513"], "perm": r["lut3d_perm"],
    }
    rows = [f"{n}:{json.dumps(v, separators=(',', ':'))}," for n, v in k.items()]
    return "const D={\n" + "\n".join(rows) + "\n};\n"


def script(name: str) -> str:
    text = (ROOT / "web" / f"{name}.js").read_text(encoding="utf-8")
    lines = [ln.strip() for ln in text.splitlines()]
    body = "\n".join(ln for ln in lines if ln and not ln.startswith("//")) + "\n"
    return camera_constants() + body if name == "cube" else body


def render(name: str) -> str:
    rows = []
    for line in script(name).splitlines():
        line = line.replace("\\", "\\\\").replace('"', '\\"').replace("??", '?""?')
        rows.append(f'"{line}\\n"')
    guard = f"ZVP_SHARE_{name.upper()}_H"
    return (
        f"#ifndef {guard}\n#define {guard}\n\n"
        f"/* Generated from web/{name}.js by tools/gen_share_js.py. Do not edit. */\n"
        f"static const char g_zvp_share_{name}_js[] =\n" + "\n".join(rows) + ";\n\n#endif\n"
    )


def main() -> int:
    if "--print" in sys.argv[1:]:
        sys.stdout.write(script(sys.argv[sys.argv.index("--print") + 1]))
        return 0
    stale = 0
    for name in ("looks", "cube"):
        out, text = ROOT / "include" / f"zvp_share_{name}.h", render(name)
        if "--check" not in sys.argv[1:]:
            out.write_text(text, encoding="utf-8")
            print(f"{out.relative_to(ROOT)}: {len(text)} bytes")
        elif not out.exists() or out.read_text(encoding="utf-8") != text:
            print(f"{out.relative_to(ROOT)} is stale: run tools/gen_share_js.py")
            stale = 1
    return stale


if __name__ == "__main__":
    sys.exit(main())
