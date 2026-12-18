"""
Kupferflächen hinzufügen und füllen (KiCad-Python):
  GND     auf F.Cu + B.Cu im Hauptbereich
  GND_ISO auf F.Cu + B.Cu in der isolierten Insel, >= 3 mm Abstand zum Hauptbereich
Aufruf: "<KiCad>/bin/python.exe" gen/finish_pcb.py
"""
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import design  # noqa: E402
from gen_pcb import V, PCB, add_rule_area  # noqa: E402

GAP = 1.5   # Abstand jeder Fläche zur Inselgrenze -> 3 mm zwischen GND und GND_ISO


def add_zone(board, net, pts, name):
    lset = pcbnew.LSET()
    lset.AddLayer(pcbnew.F_Cu)
    lset.AddLayer(pcbnew.B_Cu)
    z = pcbnew.ZONE(board)
    z.SetLayerSet(lset)
    z.SetNet(board.FindNet(net))
    z.SetZoneName(name)
    z.SetLocalClearance(pcbnew.FromMM(0.4))
    z.SetMinThickness(pcbnew.FromMM(0.3))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetThermalReliefGap(pcbnew.FromMM(0.5))
    z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.5))
    o = z.Outline()
    o.NewOutline()
    for (x, y) in pts:
        p = V(x, y)
        o.Append(p.x, p.y)
    board.Add(z)
    return z


def main():
    board = pcbnew.LoadBoard(PCB)
    for z in list(board.Zones()):
        if not z.GetIsRuleArea():
            board.Remove(z)
    W, H = design.BOARD_W, design.BOARD_H
    mx1, mx2 = design.MOAT_X
    my1, my2 = design.MOAT_Y
    e = 0.5
    # Flächen enden am Sperrgraben -> 4 mm Abstand zwischen GND und GND_ISO
    add_zone(board, "GND", [(e, e), (W - e, e), (W - e, my1), (mx1, my1), (mx1, H - e), (e, H - e)],
             "GND Hauptbereich")
    add_zone(board, "GND_ISO", [(mx2, my2), (W - e, my2), (W - e, H - e), (mx2, H - e)],
             "GND_ISO Messseite")
    # Regelbereich erst nach dem Routen anlegen (Freerouting würde ihn als Sperrfläche behandeln):
    # unmittelbar an den U8-Pins gilt deren eigener Pinabstand (2,54 mm Raster).
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    pcbnew.SaveBoard(PCB, board)
    print("Kupferflächen gefüllt:", PCB)


if __name__ == "__main__":
    main()
