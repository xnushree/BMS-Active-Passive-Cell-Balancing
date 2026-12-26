"""Cross-check the paper's tables and headline numbers against the raw REST-row logs."""
import csv, pathlib, sys
D = pathlib.Path(__file__).resolve().parents[1] / "data"
load = lambda n: list(csv.DictReader(open(D / f"{n}.csv")))
fails = 0
def check(name, ok):
    global fails
    fails += not ok
    print("PASS" if ok else "FAIL", name)

for mode, table, num in (("passive", "paper_table3_passive", "III"), ("active", "paper_table4_active", "IV")):
    log = {int(r["t_s"]): r for r in load(f"{mode}_rest_log")}
    rows = load(table)
    common = [r for r in rows if int(r["t_s"]) in log]
    check(f"Table {num}: {len(common)} of {len(rows)} rows present in the log and identical",
          all(float(v) == float(log[int(r["t_s"])][k]) for r in common for k, v in r.items() if k in log[int(r["t_s"])]))
    missing = [r["t_s"] for r in rows if int(r["t_s"]) not in log]
    print(f"     not in the supplied log, so unverifiable: t = {', '.join(missing)}")
    cells = lambda r: [float(r[f"v{i}"]) for i in range(1, 5)]
    check(f"{mode}: dV and pack voltage agree with cell voltages in every log row",
          all(abs((max(cells(r)) - min(cells(r))) * 1000 - float(r["dv_mv"])) <= 1.2
              and abs(sum(cells(r)) - float(r["pack_v"])) <= 0.003 for r in log.values()))
    d0, d1 = float(rows[0]["dv_mv"]), float(rows[-1]["dv_mv"])
    span = int(rows[-1]["t_s"]) - int(rows[0]["t_s"])
    print(f"     spread {d0} -> {d1} mV = {d1 - d0:+.1f} mV in {span} s ({(d1 - d0) / span:+.3f} mV/s)")
sys.exit(1 if fails else 0)
