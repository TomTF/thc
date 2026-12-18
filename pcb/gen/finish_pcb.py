"""
Add and fill the copper zones (KiCad Python):
  GND     on F.Cu + B.Cu in the main area
  GND_ISO on F.Cu + B.Cu in the isolated island, >= 3 mm clearance to the main area
Usage: "<KiCad>/bin/python.exe" gen/finish_pcb.py
"""
import os
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import design  # noqa: E402
from gen_pcb import V, PCB, add_rule_area  # noqa: E402

GAP = 1.5   # clearance of each zone to the island border -> 3 mm between GND and GND_ISO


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
    # zones end at the isolation gap -> 4 mm clearance between GND and GND_ISO
    add_zone(board, "GND", [(e, e), (W - e, e), (W - e, my1), (mx1, my1), (mx1, H - e), (e, H - e)],
             "GND Hauptbereich")
    add_zone(board, "GND_ISO", [(mx2, my2), (W - e, my2), (W - e, H - e), (mx2, H - e)],
             "GND_ISO Messseite")
    # create the rule area only after routing (Freerouting would treat it as a keepout):
    # right at the U8 pins their own pin spacing applies (2.54 mm pitch).
    filler = pcbnew.ZONE_FILLER(board)
    filler.Fill(board.Zones())
    pcbnew.SaveBoard(PCB, board)
    print("Copper zones filled:", PCB)


if __name__ == "__main__":
    main()
