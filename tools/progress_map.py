#!/usr/bin/env python3
import argparse
import bisect
import json
import re
from pathlib import Path

CELL_BYTES = 0x800
SVG_COLUMNS = 96
SVG_CELL = 8
SVG_GAP = 2
README_START = "<!-- progress:start -->"
README_END = "<!-- progress:end -->"


def hex_int(value):
    return int(value, 16)


def load_functions(report):
    functions = []
    for unit in report["units"]:
        for function in unit.get("functions", []):
            address = function.get("metadata", {}).get("virtual_address")
            if address is None:
                continue
            functions.append((int(address), int(function["size"]), function.get("fuzzy_match_percent", 0.0) == 100.0))
    functions.sort()
    return functions


def summarize(functions, regions):
    starts = [hex_int(r["start"]) for r in regions]
    rows = [dict(r, total_bytes=0, done_bytes=0, total_functions=0, done_functions=0) for r in regions]
    unassigned = {"total_bytes": 0, "total_functions": 0}
    for address, size, done in functions:
        index = bisect.bisect_right(starts, address) - 1
        if index < 0 or address >= hex_int(regions[index]["end"]):
            unassigned["total_bytes"] += size
            unassigned["total_functions"] += 1
            continue
        row = rows[index]
        row["total_bytes"] += size
        row["total_functions"] += 1
        if done:
            row["done_bytes"] += size
            row["done_functions"] += 1
    return rows, unassigned


def cells(functions, regions):
    result = []
    for region_index, region in enumerate(regions):
        start, end = hex_int(region["start"]), hex_int(region["end"])
        for cell_start in range(start, end, CELL_BYTES):
            result.append([cell_start, min(cell_start + CELL_BYTES, end), region_index, 0, 0])
    keys = [c[0] for c in result]
    for address, size, done in functions:
        position = address
        remaining = size
        while remaining > 0:
            index = bisect.bisect_right(keys, position) - 1
            if index < 0 or position >= result[index][1]:
                break
            take = min(remaining, result[index][1] - position)
            result[index][3] += take
            if done:
                result[index][4] += take
            position += take
            remaining -= take
    return result


def percent(done, total):
    return 100.0 * done / total if total else 0.0


def fmt_pct(value):
    if value == 0:
        return "0%"
    if value < 0.1:
        return f"{value:.3f}%"
    if 99.9 < value < 100:
        return f"{value:.2f}%"
    return f"{value:.1f}%"


def render_markdown(rows, groups, group_totals, total):
    lines = [
        f"**{fmt_pct(percent(total['done_bytes'], total['total_bytes']))} of the code is decompiled** "
        f"({total['done_bytes']:,} of {total['total_bytes']:,} bytes, "
        f"{total['done_functions']:,} of {total['total_functions']:,} functions).",
        "",
        "| Part | Code | Functions done | Done |",
        "|---|---:|---:|---:|",
    ]
    for key, group in groups.items():
        g = group_totals[key]
        lines.append(
            f"| {group['label']} | {g['total_bytes']:,} B | {g['done_functions']:,} / {g['total_functions']:,} | "
            f"{fmt_pct(percent(g['done_bytes'], g['total_bytes']))} |"
        )
    lines += [
        "",
        "<details>",
        "<summary>By library</summary>",
        "",
        "| Library | Range | Code | Functions done | Done |",
        "|---|---|---:|---:|---:|",
    ]
    for row in rows:
        mark = "" if row["exact"] else " (approx.)"
        lines.append(
            f"| {row['name']}{mark} | `{row['start'][2:]}`–`{row['end'][2:]}` | {row['total_bytes']:,} B | "
            f"{row['done_functions']:,} / {row['total_functions']:,} | {fmt_pct(percent(row['done_bytes'], row['total_bytes']))} |"
        )
    lines += [
        "",
        "\"approx.\" means the start or end of the range is estimated from the library's version string "
        "and decomp-toolkit's object split, not confirmed by a symbol.",
        "",
        "</details>",
    ]
    return "\n".join(lines)


def render_svg(data):
    groups = data["groups"]
    total = data["total"]
    grid = data["cells"]
    rows_count = (len(grid) + SVG_COLUMNS - 1) // SVG_COLUMNS
    pad = 20
    grid_top = 92
    width = pad * 2 + SVG_COLUMNS * (SVG_CELL + SVG_GAP) - SVG_GAP
    height = grid_top + rows_count * (SVG_CELL + SVG_GAP) - SVG_GAP + 44
    out = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" '
        'font-family="-apple-system, Segoe UI, Helvetica, Arial, sans-serif">',
        f'<rect width="{width}" height="{height}" rx="10" fill="#ffffff" stroke="#e2e2e2"/>',
        f'<text x="{pad}" y="32" font-size="18" font-weight="600" fill="#191919">Code progress</text>',
        f'<text x="{pad}" y="54" font-size="13" fill="#666666">'
        f'{fmt_pct(percent(total["done_bytes"], total["total_bytes"]))} decompiled · '
        f'{total["done_bytes"]:,} of {total["total_bytes"]:,} bytes · '
        f'{total["done_functions"]:,} of {total["total_functions"]:,} functions</text>',
    ]
    x = pad
    for key, group in groups.items():
        out.append(f'<rect x="{x}" y="66" width="11" height="11" rx="2" fill="{group["color"]}"/>')
        out.append(f'<text x="{x + 16}" y="76" font-size="12" fill="#666666">{group["label"]}</text>')
        x += 16 + round(6.4 * len(group["label"])) + 20
    for index, (start, end, region_index, size, done) in enumerate(grid):
        color = groups[data["rows"][region_index]["group"]]["color"]
        cx = pad + (index % SVG_COLUMNS) * (SVG_CELL + SVG_GAP)
        cy = grid_top + (index // SVG_COLUMNS) * (SVG_CELL + SVG_GAP)
        out.append(f'<rect x="{cx}" y="{cy}" width="{SVG_CELL}" height="{SVG_CELL}" rx="1.5" fill="{color}" fill-opacity="0.22"/>')
        if size and done:
            filled = SVG_CELL * done / size
            out.append(
                f'<rect x="{cx}" y="{cy + SVG_CELL - filled:.2f}" width="{SVG_CELL}" height="{filled:.2f}" rx="1.5" fill="{color}"/>'
            )
    footer = grid_top + rows_count * (SVG_CELL + SVG_GAP) + 22
    out.append(
        f'<text x="{pad}" y="{footer}" font-size="12" fill="#666666">Each square is {CELL_BYTES:,} bytes of code in '
        "executable order. Light: still to do. Solid: decompiled and matching.</text>"
    )
    out.append("</svg>")
    return "\n".join(out) + "\n"


PAGE = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Toys Rumble: decompilation progress map</title>
<style>
.viz-root {
  color-scheme: light;
  --surface-1: #ffffff; --surface-2: #f6f6f6; --border: #e2e2e2;
  --text-primary: #191919; --text-secondary: #666666;
  --todo-alpha: 0.22;
}
@media (prefers-color-scheme: dark) {
  :root:where(:not([data-theme="light"])) .viz-root {
    color-scheme: dark;
    --surface-1: #191919; --surface-2: #222222; --border: #333333;
    --text-primary: #efefef; --text-secondary: #9c9c9c;
    --todo-alpha: 0.28;
  }
}
:root[data-theme="dark"] .viz-root {
  color-scheme: dark;
  --surface-1: #191919; --surface-2: #222222; --border: #333333;
  --text-primary: #efefef; --text-secondary: #9c9c9c;
  --todo-alpha: 0.28;
}
html, body { margin: 0; }
.viz-root { background: var(--surface-1); color: var(--text-primary); font: 14px/1.45 system-ui, -apple-system, "Segoe UI", sans-serif; padding: 24px; min-height: 100vh; box-sizing: border-box; }
h1 { font-size: 20px; margin: 0 0 4px; }
h2 { font-size: 15px; margin: 28px 0 10px; }
.sub { color: var(--text-secondary); margin: 0 0 20px; }
.tiles { display: grid; grid-template-columns: repeat(auto-fit, minmax(190px, 1fr)); gap: 12px; }
.tile { background: var(--surface-2); border: 1px solid var(--border); border-radius: 8px; padding: 12px 14px; }
.tile .k { color: var(--text-secondary); font-size: 12px; }
.tile .v { font-size: 24px; font-weight: 600; font-variant-numeric: tabular-nums; }
.tile .d { color: var(--text-secondary); font-size: 12px; font-variant-numeric: tabular-nums; }
.legend { display: flex; flex-wrap: wrap; gap: 6px 18px; margin: 0 0 10px; color: var(--text-secondary); font-size: 12px; }
.legend span { display: inline-flex; align-items: center; gap: 6px; }
.sw { width: 12px; height: 12px; border-radius: 3px; display: inline-block; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, 9px); gap: 2px; }
.cell { width: 9px; height: 9px; border-radius: 2px; position: relative; overflow: hidden; }
.cell .bg { position: absolute; inset: 0; opacity: var(--todo-alpha); }
.cell .fg { position: absolute; left: 0; bottom: 0; right: 0; }
.cell:hover { outline: 2px solid var(--text-primary); outline-offset: 1px; z-index: 1; }
.cell.sel { outline: 2px solid var(--text-primary); }
.tip { position: fixed; pointer-events: none; background: var(--surface-2); color: var(--text-primary); border: 1px solid var(--border); border-radius: 6px; padding: 6px 9px; font-size: 12px; box-shadow: 0 2px 8px rgba(0,0,0,.15); display: none; max-width: 320px; z-index: 10; }
.tip b { display: block; }
.tip .m { color: var(--text-secondary); font-variant-numeric: tabular-nums; }
table { border-collapse: collapse; width: 100%; font-variant-numeric: tabular-nums; }
th, td { text-align: left; padding: 6px 8px; border-bottom: 1px solid var(--border); vertical-align: middle; }
th { color: var(--text-secondary); font-weight: 500; font-size: 12px; }
td.n, th.n { text-align: right; }
tr.r:hover { background: var(--surface-2); cursor: pointer; }
.bar { position: relative; height: 8px; border-radius: 4px; overflow: hidden; min-width: 80px; }
.bar .bg { position: absolute; inset: 0; opacity: var(--todo-alpha); }
.bar .fg { position: absolute; left: 0; top: 0; bottom: 0; border-radius: 4px; }
.approx { color: var(--text-secondary); font-size: 11px; }
.muted { color: var(--text-secondary); font-size: 12px; }
code { font-size: 12px; }
</style>
</head>
<body>
<div class="viz-root">
<h1>Toys Rumble (WPSE): decompilation progress map</h1>
<p class="sub">main.dol code from 0x80004000 to 0x803529C0. Built from <code>build/WPSE/report.json</code> (objdiff) and <code>config/WPSE/regions.json</code>.</p>
<div class="tiles" id="tiles"></div>
<h2>Code map</h2>
<div class="legend" id="legend"></div>
<p class="muted">Each square is __CELL__ bytes of code in executable order. Light: still to do. Solid: decompiled and matching.</p>
<div class="grid" id="grid"></div>
<h2>By library</h2>
<table>
<thead><tr><th>Library</th><th>Range</th><th class="n">Code</th><th class="n">Functions done</th><th class="n">Done</th><th>Progress</th></tr></thead>
<tbody id="rows"></tbody>
</table>
<p class="muted">"approx." means the start or end of the range is estimated from the library's version string and decomp-toolkit's object split, not confirmed by a symbol.</p>
<div class="tip" id="tip"></div>
</div>
<script>
const DATA = __DATA__;
const fmt = n => n.toLocaleString("en-US");
const pct = (d, t) => { if (!t || !d) return "0%"; const p = 100 * d / t; return (p < 0.1 ? p.toFixed(3) : p > 99.9 && p < 100 ? p.toFixed(2) : p.toFixed(1)) + "%"; };
const hex = n => "0x" + n.toString(16).toUpperCase().padStart(8, "0");
const color = g => DATA.groups[g].color;

const T = DATA.total;
const tile = (k, v, d) => `<div class="tile"><div class="k">${k}</div><div class="v">${v}</div><div class="d">${d}</div></div>`;
document.getElementById("tiles").innerHTML =
  tile("Code still to do", pct(T.total_bytes - T.done_bytes, T.total_bytes), `${fmt(T.total_bytes - T.done_bytes)} of ${fmt(T.total_bytes)} bytes`) +
  tile("Functions done", fmt(T.done_functions), `of ${fmt(T.total_functions)} (${pct(T.done_functions, T.total_functions)})`) +
  Object.entries(DATA.groups).map(([k, g]) => {
    const s = DATA.group_totals[k];
    return tile(g.label, pct(s.done_bytes, s.total_bytes) + " done", `${fmt(s.done_bytes)} of ${fmt(s.total_bytes)} bytes · ${fmt(s.done_functions)} of ${fmt(s.total_functions)} functions`);
  }).join("");

document.getElementById("legend").innerHTML = Object.entries(DATA.groups).map(([k, g]) =>
  `<span><i class="sw" style="background:${g.color}"></i>${g.label}</span>`).join("");

const grid = document.getElementById("grid");
const tip = document.getElementById("tip");
const frag = document.createDocumentFragment();
DATA.cells.forEach(([s, e, ri, total, done], i) => {
  const r = DATA.rows[ri];
  const el = document.createElement("div");
  el.className = "cell";
  el.dataset.i = i;
  el.dataset.r = ri;
  const share = total ? done / total : 0;
  el.innerHTML = `<i class="bg" style="background:${color(r.group)}"></i><i class="fg" style="background:${color(r.group)};height:${(share * 100).toFixed(1)}%"></i>`;
  frag.appendChild(el);
});
grid.appendChild(frag);
grid.addEventListener("mousemove", ev => {
  const el = ev.target.closest(".cell");
  if (!el) { tip.style.display = "none"; return; }
  const [s, e, ri, total, done] = DATA.cells[+el.dataset.i];
  const r = DATA.rows[ri];
  tip.innerHTML = `<b>${r.name}</b><span class="m">${hex(s)}–${hex(e)}<br>${fmt(done)} of ${fmt(total)} function bytes done</span>`;
  tip.style.display = "block";
  tip.style.left = Math.min(ev.clientX + 14, window.innerWidth - tip.offsetWidth - 8) + "px";
  tip.style.top = Math.min(ev.clientY + 14, window.innerHeight - tip.offsetHeight - 8) + "px";
});
grid.addEventListener("mouseleave", () => tip.style.display = "none");

const rowsEl = document.getElementById("rows");
rowsEl.innerHTML = DATA.rows.map((r, i) => {
  const share = r.total_bytes ? r.done_bytes / r.total_bytes : 0;
  const w = share > 0 ? Math.max(share * 100, 1.5) : 0;
  return `<tr class="r" data-r="${i}">
    <td><i class="sw" style="background:${color(r.group)};margin-right:8px;vertical-align:-1px"></i>${r.name}${r.exact ? "" : ' <span class="approx">approx.</span>'}<div class="muted">${r.detail}</div></td>
    <td><code>${r.start.slice(2)}–${r.end.slice(2)}</code></td>
    <td class="n">${fmt(r.total_bytes)} B</td>
    <td class="n">${fmt(r.done_functions)} / ${fmt(r.total_functions)}</td>
    <td class="n">${pct(r.done_bytes, r.total_bytes)}</td>
    <td><div class="bar"><i class="bg" style="background:${color(r.group)}"></i><i class="fg" style="background:${color(r.group)};width:${w}%"></i></div></td>
  </tr>`;
}).join("");
rowsEl.addEventListener("mouseover", ev => {
  const tr = ev.target.closest("tr.r");
  document.querySelectorAll(".cell.sel").forEach(c => c.classList.remove("sel"));
  if (tr) document.querySelectorAll(`.cell[data-r="${tr.dataset.r}"]`).forEach(c => c.classList.add("sel"));
});
rowsEl.addEventListener("mouseleave", () => document.querySelectorAll(".cell.sel").forEach(c => c.classList.remove("sel")));
</script>
</body>
</html>
"""


def update_readme(path, markdown):
    text = path.read_text(encoding="utf-8")
    pattern = re.compile(re.escape(README_START) + r".*?" + re.escape(README_END), re.S)
    if not pattern.search(text):
        raise SystemExit(f"{path} has no {README_START} ... {README_END} block")
    path.write_text(pattern.sub(lambda _: f"{README_START}\n{markdown}\n{README_END}", text), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description="Render the decompilation progress map by library.")
    parser.add_argument("--report", type=Path, default=Path("build/WPSE/report.json"))
    parser.add_argument("--regions", type=Path, default=Path("config/WPSE/regions.json"))
    parser.add_argument("--html", type=Path, default=Path("build/WPSE/progress-map.html"))
    parser.add_argument("--svg", type=Path, default=Path("docs/progress-map.svg"))
    parser.add_argument("--readme", type=Path, default=Path("README.md"))
    args = parser.parse_args()

    report = json.loads(args.report.read_text(encoding="utf-8"))
    config = json.loads(args.regions.read_text(encoding="utf-8"))
    regions = sorted(config["regions"], key=lambda r: hex_int(r["start"]))
    functions = load_functions(report)
    rows, unassigned = summarize(functions, regions)

    groups = config["groups"]
    fields = ("total_bytes", "done_bytes", "total_functions", "done_functions")
    group_totals = {k: dict.fromkeys(fields, 0) for k in groups}
    for row in rows:
        for field in fields:
            group_totals[row["group"]][field] += row[field]
    total = {field: sum(g[field] for g in group_totals.values()) for field in fields}
    total["total_bytes"] += unassigned["total_bytes"]
    total["total_functions"] += unassigned["total_functions"]

    data = {
        "groups": groups,
        "group_totals": group_totals,
        "total": total,
        "rows": [{k: row[k] for k in ("name", "detail", "start", "end", "group", "exact", *fields)} for row in rows],
        "cells": cells(functions, regions),
    }
    args.html.parent.mkdir(parents=True, exist_ok=True)
    args.html.write_text(
        PAGE.replace("__DATA__", json.dumps(data, ensure_ascii=False).replace("</", "<\\/")).replace("__CELL__", f"{CELL_BYTES:,}"),
        encoding="utf-8",
    )
    args.svg.parent.mkdir(parents=True, exist_ok=True)
    args.svg.write_text(render_svg(data), encoding="utf-8")
    markdown = render_markdown(rows, groups, group_totals, total)
    if args.readme.exists():
        update_readme(args.readme, markdown)
    print(markdown)
    print()
    print(f"outside known ranges: {unassigned['total_functions']} functions ({unassigned['total_bytes']:,} B)")
    print(f"html: {args.html}\nsvg: {args.svg}")


if __name__ == "__main__":
    main()
