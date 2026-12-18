"""
Autorouting with Freerouting (KiCad Python):
  THC.kicad_pcb -> THC.dsn -> Freerouting -> THC.ses -> THC.kicad_pcb (with traces)
Usage: "<KiCad>/bin/python.exe" gen/route.py <path/to/freerouting-cli.exe> [passes]
"""
import os
import subprocess
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
PCB_DIR = os.path.dirname(HERE)
PCB = os.path.join(PCB_DIR, "THC.kicad_pcb")
DSN = os.path.join(PCB_DIR, "THC.dsn")
SES = os.path.join(PCB_DIR, "THC.ses")


def main():
    fr = sys.argv[1]
    passes = sys.argv[2] if len(sys.argv) > 2 else "40"
    board = pcbnew.LoadBoard(PCB)
    # remove existing traces/vias (re-routing)
    for t in list(board.GetTracks()):
        board.Remove(t)
    if not pcbnew.ExportSpecctraDSN(board, DSN):
        raise SystemExit("DSN export failed")
    if os.path.exists(SES):
        os.remove(SES)
    # fr = path to the Freerouting install folder (contains runtime/ and app/) or to a .jar.
    # note: freerouting-cli.exe 2.5.0 (native build) crashes while routing -> use the Java variant.
    if fr.lower().endswith(".jar"):
        cmd = ["java", "-jar", fr]
    elif os.path.isdir(fr):
        cmd = [os.path.join(fr, "freerouting.exe")]      # jpackage launcher from the MSI
    else:
        cmd = [fr]
    r = subprocess.run(cmd + ["-de", DSN, "-do", SES, "-mp", passes, "--gui.enabled=false"],
                       capture_output=True, text=True, encoding="utf-8", errors="replace",
                       stdin=subprocess.DEVNULL)
    tail = (r.stdout + r.stderr).strip().splitlines()[-15:]
    print("\n".join(tail))
    if not os.path.exists(SES):
        raise SystemExit("Freerouting did not produce a .ses")
    if not pcbnew.ImportSpecctraSES(board, SES):
        raise SystemExit("SES import failed")
    pcbnew.SaveBoard(PCB, board)
    n_tr = sum(1 for t in board.GetTracks() if t.GetClass() == "PCB_TRACK")
    n_via = sum(1 for t in board.GetTracks() if t.GetClass() == "PCB_VIA")
    print("Traces:", n_tr, "vias:", n_via)


if __name__ == "__main__":
    main()
