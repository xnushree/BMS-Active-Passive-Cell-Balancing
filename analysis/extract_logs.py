"""Convert docs/reference/balancing_log.pdf into CSV files (no values are altered)."""
import csv, pathlib, pdfplumber
ROOT = pathlib.Path(__file__).resolve().parents[1]
HEAD = "t_s,mode,phase,v1,v2,v3,v4,pack_v,dv_mv,bleed,caps,shuttles,status,fault".split(",")
rows = {"ACTIVE": [], "PASSIVE": []}
with pdfplumber.open(ROOT / "docs/reference/balancing_log.pdf") as pdf:
    for page in pdf.pages:
        for line in page.extract_text().split("\n"):
            f = line.split()
            if len(f) == len(HEAD) and f[0].isdigit() and f[1] in rows:
                rows[f[1]].append(f)
for mode, data in rows.items():
    with open(ROOT / f"data/{mode.lower()}_rest_log.csv", "w", newline="") as out:
        w = csv.writer(out); w.writerow(HEAD); w.writerows(data)
    print(mode, len(data), "rows")
