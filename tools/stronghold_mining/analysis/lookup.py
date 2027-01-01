#!/usr/bin/env python3
"""Quick CLI lookup for speedrunners and seed-finders.

Runner mode — look up the recommended spot/plan for your spawn map coordinates:
    python lookup.py plan --data ../../../stronghold_data --tag small --x 48 --z -96

Seed-finder mode — filter sampled seeds for fast-stronghold / god-seed candidates:
    python lookup.py seeds --data ../../../stronghold_data --tag small --max-portal-dist 64 --min-chests 2 --top 20
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np
import pandas as pd

sys.path.insert(0, str(Path(__file__).resolve().parent))
import shlib as S  # noqa: E402


def _parse_range(s: str) -> tuple[int, int] | None:
    if not isinstance(s, str) or ".." not in s:
        return None
    a, b = s.split("..", 1)
    return int(a), int(b)


def _match_cell(df: pd.DataFrame, x: int, z: int) -> pd.Series | None:
    other = None
    for _, row in df.iterrows():
        xr = _parse_range(str(row["you spawn at x"]))
        zr = _parse_range(str(row["z"]))
        if xr is None or zr is None:
            other = row
            continue
        if xr[0] <= x <= xr[1] and zr[0] <= z <= zr[1]:
            return row
    return other


def _cell_label(row: pd.Series) -> str:
    x = str(row["you spawn at x"])
    z = row["z"]
    if pd.isna(z) or str(z).strip() == "":
        return x
    return f"({x}, {z})"


def cmd_plan(a: argparse.Namespace) -> None:
    report_dir = Path(a.reports) if a.reports else Path(a.data) / "reports" / a.tag
    if not report_dir.exists():
        raise SystemExit(f"{report_dir} not found — run report.py (and optionally multistep.py) first")

    print(f"Spawn lookup for ({a.x}, {a.z}) in {report_dir}:")
    found_any = False

    for path in sorted(report_dir.glob("plan_*.csv")):
        df = pd.read_csv(path)
        row = _match_cell(df, a.x, a.z)
        if row is None:
            continue
        found_any = True
        print(f"  [{path.stem}] cell {_cell_label(row)}: "
              f"{row['do']}  (chance {row['chance (test)']}, travel {row['travel']})")

    for path in sorted(report_dir.glob("multistep_plans_*.csv")):
        df = pd.read_csv(path)
        row = _match_cell(df, a.x, a.z)
        if row is None:
            continue
        found_any = True
        print(f"  [{path.stem}] cell {_cell_label(row)}: "
              f"{row['plan']}  (chance {row['chance']}, time {row['seconds']}s)")

    if not found_any:
        print("  No plan CSVs found in report directory.")


def cmd_seeds(a: argparse.Namespace) -> None:
    run = S.load_run(a.data, a.tag)
    cols = ["sample", "seed", "balanced", "spawn_x", "spawn_z", "sh_x", "sh_z", "sh_biome",
            "portal_x", "portal_z", "portal_biome", "portal_y", "portal_depth",
            "sh_top_y", "pieces", "libraries", "altar_chests"]
    df = S.load_seeds(run, columns=cols)
    df["portal_dist"] = np.hypot(df["spawn_x"] - df["portal_x"], df["spawn_z"] - df["portal_z"])
    df["sh_dist"] = np.hypot(df["spawn_x"] - df["sh_x"], df["spawn_z"] - df["sh_z"])

    mask = np.ones(len(df), dtype=bool)
    if a.balanced:
        mask &= df["balanced"] == 1
    if a.max_portal_dist is not None:
        mask &= df["portal_dist"] <= a.max_portal_dist
    if a.max_sh_dist is not None:
        mask &= df["sh_dist"] <= a.max_sh_dist
    if a.max_depth is not None and "portal_depth" in df.columns:
        mask &= df["portal_depth"] <= a.max_depth
    if a.min_top_y is not None and "sh_top_y" in df.columns:
        mask &= df["sh_top_y"] >= a.min_top_y
    if a.min_libraries is not None and "libraries" in df.columns:
        mask &= df["libraries"] >= a.min_libraries
    if a.min_chests is not None and "altar_chests" in df.columns:
        mask &= df["altar_chests"] >= a.min_chests
    if a.under_water and "portal_biome" in df.columns:
        mask &= S.biome_table(df["portal_biome"].to_numpy(), S.IS_WATER)

    hits = df.loc[mask].sort_values(a.sort_by, ascending=(a.sort_by != "sh_top_y"))
    print(f"Matched {len(hits):,} / {len(df):,} worlds in tag '{a.tag}' (showing top {min(len(hits), a.top)}):")
    if len(hits) == 0:
        return
    show = ["seed", "spawn_x", "spawn_z", "portal_x", "portal_y", "portal_z", "portal_dist", "sh_top_y"]
    for opt in ("portal_depth", "libraries", "altar_chests", "balanced"):
        if opt in hits.columns:
            show.append(opt)
    out = hits[show].head(a.top).copy()
    out["portal_dist"] = out["portal_dist"].map(lambda v: f"{v:.1f}")
    print(out.to_string(index=False))


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = p.add_subparsers(dest="cmd", required=True)

    p_plan = sub.add_parser("plan", help="look up recommended spot/plan for spawn coordinates")
    p_plan.add_argument("--data", required=True, help="dataset directory")
    p_plan.add_argument("--tag", required=True, help="run tag (e.g. small, small_balanced)")
    p_plan.add_argument("--reports", help="override report directory (default DATA/reports/TAG)")
    p_plan.add_argument("--x", type=int, required=True, help="your map X coordinate")
    p_plan.add_argument("--z", type=int, required=True, help="your map Z coordinate")
    p_plan.set_defaults(func=cmd_plan)

    p_seeds = sub.add_parser("seeds", help="filter dataset for speedrun / god-seed candidates")
    p_seeds.add_argument("--data", required=True, help="dataset directory")
    p_seeds.add_argument("--tag", required=True, help="run tag")
    p_seeds.add_argument("--balanced", action="store_true", help="only Find Balanced Seed matches")
    p_seeds.add_argument("--max-portal-dist", type=float, help="max horizontal distance from spawn to portal room")
    p_seeds.add_argument("--max-sh-dist", type=float, help="max horizontal distance from spawn to stronghold start")
    p_seeds.add_argument("--max-depth", type=int, help="max portal room piece depth from starter staircase")
    p_seeds.add_argument("--min-top-y", type=int, help="minimum stronghold top Y (shallow strongholds)")
    p_seeds.add_argument("--min-libraries", type=int, help="minimum library count")
    p_seeds.add_argument("--min-chests", type=int, help="minimum altar chest count")
    p_seeds.add_argument("--under-water", action="store_true", help="portal room under ocean/river biome")
    p_seeds.add_argument("--sort-by", default="portal_dist", choices=["portal_dist", "sh_dist", "sh_top_y", "portal_depth"])
    p_seeds.add_argument("--top", type=int, default=20, help="number of matching seeds to print")
    p_seeds.set_defaults(func=cmd_seeds)

    a = p.parse_args()
    a.func(a)


if __name__ == "__main__":
    main()
