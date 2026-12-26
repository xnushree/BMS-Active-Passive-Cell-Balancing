"""First-order model of one flying capacitor with the firmware's shorted gap state.
This is circuit analysis, NOT a measurement. It ignores contact resistance and relay timing spread."""
import math
C, R, GAP, F = 470e-6, 10.0, 0.010, 4.86      # F: shuttle rate from the logged counter
VA, VB = 4.272, 3.786                          # cells 4 and 3, final rested reading

def per_shuttle(gap):
    a = math.exp(-gap / (R * C))               # fraction of capacitor voltage surviving the gap
    return C * (VA - a * VB), C * (a * VA - VB) # charge leaving cell a, charge arriving at cell b

if __name__ == "__main__":
    for label, gap in (("ideal (no short)", 0.0), ("10 ms gap (firmware)", GAP)):
        out_a, in_b = per_shuttle(gap)
        print(f"{label:22s} cell a loses {out_a * F * 1e3:5.2f} mA, cell b gains {in_b * F * 1e3:+5.2f} mA")
