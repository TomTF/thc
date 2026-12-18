"""
THC board Rev A — central circuit description (simplified version).

The schematic (gen_sch.py) and the board (gen_pcb.py) are generated from this
file. Each line: reference, symbol (lib:name), value, footprint,
{pin number: net}, schematic group, optional note.
The positions on the board are collected in PLACE (below).

Net None = pin deliberately left unconnected (no-connect).

Removed compared with the first draft (simplification 12.11.2026):
hardware watchdog (U3, C6–C8, D4–D6, R15), TVS diode D2, reverse polarity diodes
D7/D9 at the optocouplers, I2C pull-ups R30/R31 (they are on the OLED module),
debounce capacitors C16–C18.
After the independent review (12.11.2026): relay stage (K1, Q1, D10, R21–R23) replaced by
PhotoMOS solid-state relay U7, E-stop terminal X6 dropped (the E-stop NC contact belongs in
the start line CPC 3), clamp diodes D12/D13 dropped (leakage current distorts the measurement),
U1 → TSR 1-2450 (up to 36 V), U8 → TMA 0505S (3.6 mm creepage), pulldowns R15/R30 on the
ESP32 inputs of the multiplexer, start filter C6, mounting hole H5 on the measurement island.
The reference numbers of the other parts stay
unchanged so that all documents stay correct — gaps in the numbering are intended.
"""

# footprint shorthands
R_FP   = "Resistor_THT:R_Axial_DIN0207_L6.3mm_D2.5mm_P10.16mm_Horizontal"
C_FP   = "Capacitor_THT:C_Disc_D5.0mm_W2.5mm_P5.00mm"
CP5_FP = "Capacitor_THT:CP_Radial_D5.0mm_P2.00mm"
CP6_FP = "Capacitor_THT:CP_Radial_D6.3mm_P2.50mm"
CP8_FP = "Capacitor_THT:CP_Radial_D8.0mm_P3.50mm"
D35_FP = "Diode_THT:D_DO-35_SOD27_P7.62mm_Horizontal"
D41_FP = "Diode_THT:D_DO-41_SOD81_P10.16mm_Horizontal"
LED_FP = "LED_THT:LED_D3.0mm"
OPTO_FP = "Package_DIP:DIP-4_W7.62mm_Socket"
TO92_FP = "Package_TO_SOT_THT:TO-92_Inline_Wide"


def term(n):
    return "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-%d-5.08_1x%02d_P5.08mm_Horizontal" % (n, n)


def sock(n):
    return "Connector_PinSocket_2.54mm:PinSocket_1x%02d_P2.54mm_Vertical" % n


# nets that belong to the galvanically isolated measurement side
ISO_NETS = {"ARC_P", "ARC_MEAS", "GND_ISO", "5V_ISO", "3V3_ISO", "SDA_ISO", "SCL_ISO"}

# net classes (wider traces)
POWER_NETS = {"+24V_IN", "+24V_F", "+24V", "+5V", "GND"}

# start circuit of the plasma cutter (CPC 3/4): its own potential, larger clearance
PLASMA_NETS = {"TORCH_A", "TORCH_B"}

PARTS = []


def sch_net(n):
    """Net name as KiCad derives it from the schematic (locally named nets only: '/NAME').
    layout_sch.py writes the mapping to netnames.json."""
    import json
    import os
    p = os.path.join(os.path.dirname(os.path.abspath(__file__)), "netnames.json")
    if not hasattr(sch_net, "_m"):
        sch_net._m = json.load(open(p, encoding="utf-8")) if os.path.exists(p) else {}
    return sch_net._m.get(n, n)


def P(ref, sym, val, fp, pins, grp, note=None):
    PARTS.append(dict(ref=ref, sym=sym, val=val, fp=fp, pins=pins, pos=None, grp=grp, note=note))


# ------------------------------------------------------------------ power supply
P("X1", "Connector:Screw_Terminal_01x02", "24V IN", term(2), {1: "+24V_IN", 2: "GND"}, "Versorgung")
P("F1", "Device:Polyfuse", "PTC 0,5 A / 30 V", "Fuse:Fuse_Bourns_MF-RHT050", {1: "+24V_IN", 2: "+24V_F"}, "Versorgung")
P("D1", "Diode:1N5819", "1N5819", D41_FP, {1: "+24V", 2: "+24V_F"}, "Versorgung", "Verpolschutz")
P("C1", "Device:C_Polarized", "47µ/50V", CP8_FP, {1: "+24V", 2: "GND"}, "Versorgung")
P("U1", "Converter_DCDC:TSR_1-2450", "TSR 1-2450", "Converter_DCDC:Converter_DCDC_TRACO_TSR-1_THT",
  {1: "+24V", 2: "GND", 3: "+5V"}, "Versorgung", "Schaltregler 6,5–36 V → 5 V, Pinout wie 7805")
P("C2", "Device:C_Polarized", "22µ/25V", CP6_FP, {1: "+5V", 2: "GND"}, "Versorgung")
P("C3", "Device:C", "100n", C_FP, {1: "+5V", 2: "GND"}, "Versorgung")
P("C4", "Device:C_Polarized", "100µ/16V", CP6_FP, {1: "+5V", 2: "GND"}, "Versorgung")
P("R1", "Device:R", "1k", R_FP, {1: "+5V", 2: "LED_PWR"}, "Versorgung")
P("D3", "Device:LED", "grün PWR", LED_FP, {2: "LED_PWR", 1: "GND"}, "Versorgung")

# ------------------------------------------------------------------ ESP32 DevKit (30 pins, DOIT layout)
# antenna points down, USB towards the top board edge.
ESP_L = {1: None, 2: "ZSTEP_3V", 3: "ZDIR_3V", 4: "XSTEP_3V", 5: "YSTEP_3V", 6: "ENC_A", 7: "ENC_B",
         8: "ENC_SW", 9: "EN_IN", 10: "ARC_IN", 11: None, 12: None, 13: "MUX_RB", 14: "GND", 15: "+5V"}
ESP_R = {1: None, 2: "SCL0", 3: None, 4: None, 5: "SDA0", 6: "SCL1", 7: "SDA1", 8: None, 9: "ZDIR_ESP",
         10: "ZSTEP_ESP", 11: "SEL_ESP", 12: None, 13: None, 14: "GND", 15: "+3V3"}
P("J1", "Connector_Generic:Conn_01x15", "ESP32 links (EN…VIN)", sock(15), ESP_L, "ESP32")
P("J2", "Connector_Generic:Conn_01x15", "ESP32 rechts 25,4 mm", sock(15), ESP_R, "ESP32")
P("J3", "Connector_Generic:Conn_01x15", "ESP32 rechts 22,86 mm (alternativ)", sock(15), ESP_R,
  "ESP32", "nur eine der Reihen J2/J3 bestücken")

# ------------------------------------------------------------------ Corgi inputs, level shifters
P("X2", "Connector:Screw_Terminal_01x06", "Corgi STEP", term(6),
  {1: "ZSTEP_IN", 2: "ZDIR_IN", 3: "XSTEP_IN", 4: "YSTEP_IN", 5: "GND", 6: "GND"}, "Anschlüsse")
for i, sig in enumerate(["ZSTEP", "ZDIR", "XSTEP", "YSTEP"]):
    P("R%d" % (2 + 2 * i), "Device:R", "10k", R_FP, {1: sig + "_IN", 2: sig + "_3V"}, "Pegelwandler")
    P("R%d" % (3 + 2 * i), "Device:R", "20k", R_FP, {1: sig + "_3V", 2: "GND"}, "Pegelwandler")

# ------------------------------------------------------------------ Multiplexer
P("U2", "74xx:74LS157", "74ACT157", "Package_DIP:DIP-16_W7.62mm_Socket",
  {1: "SEL", 2: "ZSTEP_IN", 3: "ZSTEP_ESP", 4: "ZSTEP_Y", 5: "ZDIR_IN", 6: "ZDIR_ESP", 7: "ZDIR_Y", 8: "GND",
   9: None, 10: "GND", 11: "GND", 12: None, 13: "GND", 14: "GND", 15: "GND", 16: "+5V"},
  "Multiplexer", "74ACT157 (±24 mA); Notbehelf 74HCT157/257")
P("C5", "Device:C", "100n", C_FP, {1: "+5V", 2: "GND"}, "Multiplexer")
P("R10", "Device:R", "33", R_FP, {1: "ZSTEP_Y", 2: "ZSTEP_OUT"}, "Multiplexer")
P("R11", "Device:R", "33", R_FP, {1: "ZDIR_Y", 2: "ZDIR_OUT"}, "Multiplexer")
P("R12", "Device:R", "1k", R_FP, {1: "SEL_ESP", 2: "SEL"}, "Multiplexer")
P("R13", "Device:R", "10k", R_FP, {1: "SEL", 2: "GND"}, "Multiplexer", "Fail-Safe-Pulldown")
P("R14", "Device:R", "1k", R_FP, {1: "SEL", 2: "MUX_RB"}, "Multiplexer")
P("R15", "Device:R", "47k", R_FP, {1: "ZSTEP_ESP", 2: "GND"}, "Multiplexer", "definierter Pegel, solange der ESP32 im Reset ist")
P("R30", "Device:R", "47k", R_FP, {1: "ZDIR_ESP", 2: "GND"}, "Multiplexer", "definierter Pegel, solange der ESP32 im Reset ist")

# ------------------------------------------------------------------ optocouplers: enable, Arc OK, torch
P("X3", "Connector:Screw_Terminal_01x06", "Corgi Steuerung", term(6),
  {1: "EN_P", 2: "EN_N", 3: "TORCH_P", 4: "TORCH_N", 5: "ARCOK_C", 6: "ARCOK_E"}, "Anschlüsse")
P("R16", "Device:R", "470", R_FP, {1: "EN_P", 2: "EN_LED"}, "Enable")
P("U4", "Isolator:PC817", "PC817", OPTO_FP, {1: "EN_LED", 2: "EN_N", 3: "GND", 4: "EN_IN"}, "Enable")
P("R17", "Device:R", "10k", R_FP, {1: "+3V3", 2: "EN_IN"}, "Enable")

P("R18", "Device:R", "180", R_FP, {1: "+5V", 2: "ARC_A"}, "Arc-OK", "begrenzt auch bei Kurzschluss im Kabel")
P("U5", "Isolator:PC817", "PC817", OPTO_FP, {1: "ARC_B", 2: "ARC_MID", 3: "GND", 4: "ARC_IN"}, "Arc-OK")
P("U6", "Isolator:PC817", "PC817", OPTO_FP, {1: "ARC_MID", 2: "GND", 3: "ARCOK_E", 4: "ARCOK_C"}, "Arc-OK")
P("R19", "Device:R", "10k", R_FP, {1: "+3V3", 2: "ARC_IN"}, "Arc-OK")

P("R20", "Device:R", "150", R_FP, {1: "TORCH_P", 2: "TORCH_RC"}, "Torch-Start")
P("C6", "Device:C_Polarized", "100µ/10V", CP6_FP, {1: "TORCH_RC", 2: "TORCH_N"}, "Torch-Start",
  "Startfilter: Störimpulse unter ~15 ms zünden nicht")
P("R21", "Device:R", "4k7", R_FP, {1: "TORCH_RC", 2: "TORCH_N"}, "Torch-Start",
  "entlädt C6, damit der Filter auch nach dem Abschalten wirkt")
P("D11", "Device:LED", "rot TORCH", LED_FP, {2: "TORCH_RC", 1: "TORCH_LED"}, "Torch-Start")
P("U7", "Relay_SolidState:TLP222A", "TLP222A / AQY212EH", OPTO_FP,
  {1: "TORCH_LED", 2: "TORCH_N", 3: "TORCH_A", 4: "TORCH_B"}, "Torch-Start",
  "PhotoMOS-Halbleiterrelais 60 V / 0,5 A: potenzialfreier Kontakt für CPC 3/4")

# ------------------------------------------------------------------ terminals Z driver / plasma / E-stop
P("X4", "Connector:Screw_Terminal_01x04", "Z-Treiber", term(4),
  {1: "ZSTEP_OUT", 2: "ZDIR_OUT", 3: "GND", 4: "+5V"}, "Anschlüsse")
P("X5", "Connector:Screw_Terminal_01x04", "Plasma CPC", term(4),
  {1: "TORCH_A", 2: "TORCH_B", 3: "ARC_A", 4: "ARC_B"}, "Anschlüsse",
  "Not-Aus-Öffner extern in die Leitung CPC 3 → X5.1 schalten")

# ------------------------------------------------------------------ isolated measurement side
P("X7", "Connector:Screw_Terminal_01x02", "Bogenspannung 50:1", term(2),
  {1: "ARC_P", 2: "GND_ISO"}, "Messseite", "CPC 6 (+) / CPC 5 (−)")
P("R24", "Device:R", "100k 1%", R_FP, {1: "ARC_P", 2: "ARC_MEAS"}, "Messseite")
P("R25", "Device:R", "100k 1%", R_FP, {1: "ARC_MEAS", 2: "GND_ISO"}, "Messseite")
P("C9", "Device:C", "10n C0G", C_FP, {1: "ARC_MEAS", 2: "GND_ISO"}, "Messseite")
P("U8", "Converter_DCDC_Isolated:TMA-0505S", "TMA 0505S",
  "Converter_DCDC:Converter_DCDC_TRACO_TMA-05xxS_12xxS_Single_THT",
  {1: "+5V", 2: "GND", 4: "GND_ISO", 6: "5V_ISO"}, "Messseite", "isolierter DC/DC 1 kV, Kriechstrecke 3,6 mm")
P("C10", "Device:C", "100n", C_FP, {1: "+5V", 2: "GND"}, "Messseite")
P("C11", "Device:C_Polarized", "10µ/16V", CP5_FP, {1: "5V_ISO", 2: "GND_ISO"}, "Messseite")
P("U9", "Regulator_Linear:LP2950-3.3_TO92", "LP2950-3.3", TO92_FP,
  {1: "3V3_ISO", 2: "GND_ISO", 3: "5V_ISO"}, "Messseite")
P("C12", "Device:C_Polarized", "10µ/16V", CP5_FP, {1: "3V3_ISO", 2: "GND_ISO"}, "Messseite")
P("C13", "Device:C", "100n", C_FP, {1: "3V3_ISO", 2: "GND_ISO"}, "Messseite")
P("U10", "Isolator:ISO1540", "ISO1540", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
  {1: "3V3_ISO", 2: "SDA_ISO", 3: "SCL_ISO", 4: "GND_ISO", 5: "GND", 6: "SCL1", 7: "SDA1", 8: "+3V3"},
  "Messseite", "Trennstelle — Schlitz unter dem Gehäuse")
P("C14", "Device:C", "100n", C_FP, {1: "3V3_ISO", 2: "GND_ISO"}, "Messseite")
P("C15", "Device:C", "100n", C_FP, {1: "+3V3", 2: "GND"}, "Messseite")
P("R26", "Device:R", "4k7", R_FP, {1: "3V3_ISO", 2: "SDA_ISO"}, "Messseite")
P("R27", "Device:R", "4k7", R_FP, {1: "3V3_ISO", 2: "SCL_ISO"}, "Messseite")
P("R28", "Device:R", "4k7", R_FP, {1: "+3V3", 2: "SDA1"}, "Messseite")
P("R29", "Device:R", "4k7", R_FP, {1: "+3V3", 2: "SCL1"}, "Messseite")
P("J4", "Connector_Generic:Conn_01x10", "ADS1115-Modul", sock(10),
  {1: "3V3_ISO", 2: "GND_ISO", 3: "SCL_ISO", 4: "SDA_ISO", 5: "GND_ISO", 6: None, 7: "ARC_MEAS",
   8: "GND_ISO", 9: "GND_ISO", 10: "GND_ISO"}, "Messseite",
  "VDD GND SCL SDA ADDR ALRT A0 A1 A2 A3 — Pinfolge des Moduls prüfen!")

# ------------------------------------------------------------------ control panel (remote)
P("J5", "Connector_Generic:Conn_02x05_Odd_Even", "OLED/Encoder", "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical",
  {1: "+3V3", 2: "GND", 3: "SDA0", 4: "SCL0", 5: "ENC_A", 6: "ENC_B", 7: "ENC_SW", 8: "GND", 9: "+3V3", 10: "GND"},
  "Bedienteil", "I2C-Pull-ups sitzen auf dem OLED-Modul")
P("R32", "Device:R", "10k", R_FP, {1: "+3V3", 2: "ENC_A"}, "Bedienteil")
P("R33", "Device:R", "10k", R_FP, {1: "+3V3", 2: "ENC_B"}, "Bedienteil")
P("R34", "Device:R", "10k", R_FP, {1: "+3V3", 2: "ENC_SW"}, "Bedienteil")

# ------------------------------------------------------------------ mounting
for i in range(5):
    P("H%d" % (i + 1), "Mechanical:MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3", {}, "Versorgung")

# nets marked as "powered" with PWR_FLAG (for ERC)
PWR_FLAGS = ["+24V", "GND", "+3V3", "+24V_IN"]


def all_nets():
    s = set()
    for p in PARTS:
        s.update(n for n in p["pins"].values() if n)
    return sorted(s)


# ------------------------------------------------------------------ placement
# coordinates = pad 1 (footprint origin) in mm from the top left board corner, rotation in degrees (KiCad, CCW).
# terminals: rotated so that the wire entry faces the board edge.
BOARD_W, BOARD_H = 150.0, 100.0
ISO_X, ISO_Y = 97.0, 62.0          # isolated island: x >= ISO_X and y >= ISO_Y
MOAT_X = (95.0, 99.0)              # isolation gap, vertical (no traces/zones)
MOAT_Y = (60.5, 63.5)              # isolation gap, horizontal
MOAT_U8_WINDOW = (87.0, 93.0)      # narrow gap at the U8 pads (otherwise the router cannot reach the pads)
MOAT_U10_WINDOW = (67.5, 76.5)     # at the U10 pads (SOIC) also only a narrow gap

PLACE = {
    # layout (Rev A, tidied up): on the left all Corgi terminals one below the other with their electronics next to them,
    # top middle the ESP32 module (USB towards the edge), top right the power supply, right middle the plasma interface,
    # bottom right the isolated measurement island, bottom middle the control panel.
    # --- left edge: Corgi STEP (X2), Z driver (X4), Corgi control (X3)
    "X2": (5.0, 11.0, 270), "X4": (5.0, 42.5, 270), "X3": (5.0, 64.0, 270),
    # level shifters: one row per signal at the height of the terminal pin (10k | 20k)
    "R2": (18.0, 11.0, 0), "R3": (31.0, 11.0, 0),
    "R4": (18.0, 16.08, 0), "R5": (31.0, 16.08, 0),
    "R6": (18.0, 21.16, 0), "R7": (31.0, 21.16, 0),
    "R8": (18.0, 26.24, 0), "R9": (31.0, 26.24, 0),
    # multiplexer: output resistors towards terminal X4, control resistors as a row on the right
    "U2": (30.0, 38.0, 0), "C5": (40.5, 35.5, 0),
    "R10": (26.5, 45.62, 180), "R11": (26.5, 53.24, 180),
    "R13": (43.0, 53.0, 90), "R12": (46.5, 53.0, 90), "R14": (50.0, 53.0, 90),
    "R15": (53.5, 53.0, 90), "R30": (57.0, 53.0, 90),
    # Corgi control: enable (U4), start filter + LED, Arc OK output (U6)
    "R16": (17.5, 64.0, 0), "U4": (31.0, 64.0, 0), "R17": (43.0, 74.0, 90),
    "R20": (17.5, 74.16, 0), "C6": (31.0, 74.16, 0), "D11": (40.0, 74.16, 180),
    "R21": (27.66, 79.24, 180), "U6": (31.0, 89.4, 180),
    # ESP32 DevKit (USB at the top)
    "J1": (87.0, 44.0, 180), "J2": (61.6, 44.0, 180), "J3": (64.14, 44.0, 180),
    # control panel (boxed header at the bottom edge)
    "J5": (54.0, 82.0, 0), "R32": (64.0, 88.0, 90), "R33": (67.5, 88.0, 90), "R34": (71.0, 88.0, 90),
    # power supply: at the top terminal -> PTC -> diode, below it electrolytic -> regulator -> 5 V capacitors, power LED
    "X1": (101.0, 5.5, 180), "F1": (106.5, 3.0, 0), "D1": (126.0, 4.0, 180),
    "C1": (131.0, 17.0, 0), "U1": (124.5, 15.0, 180), "C2": (109.5, 16.0, 0), "C3": (100.5, 16.0, 0),
    "C4": (93.5, 16.0, 0), "R1": (93.5, 24.0, 0), "D3": (109.5, 24.0, 180),
    # plasma interface (right edge): Arc OK input U5, series resistor R18, start relay U7
    "X5": (145.0, 52.0, 90),
    "U5": (131.0, 37.5, 180), "R19": (108.0, 37.5, 0), "R18": (117.5, 42.0, 0), "U7": (120.0, 47.0, 0),
    # isolation point (position tied to the gap) + other side
    "U10": (97.0, 72.0, 180), "C15": (90.5, 68.5, 270), "R28": (83.0, 80.0, 90), "R29": (87.0, 80.0, 90),
    "U8": (91.72, 90.0, 90), "C10": (87.5, 91.5, 90),
    # measurement island: divider/filter at X7, voltage regulator, decoupling, ADS1115 module at the bottom edge
    "X7": (145.0, 76.0, 90),
    "R24": (131.66, 77.5, 180), "R25": (121.5, 73.0, 0), "C9": (121.5, 68.5, 0),
    "U9": (113.5, 66.5, 0), "C11": (114.0, 71.5, 0), "C12": (114.0, 77.0, 0),
    "C13": (99.8, 65.2, 0), "C14": (102.5, 77.5, 90), "R26": (107.0, 79.0, 90), "R27": (110.5, 79.0, 90),
    "J4": (113.0, 97.0, 90),
    # mounting (H5 on the measurement island: nylon screw only)
    "H1": (4.0, 4.0, 0), "H2": (146.0, 3.5, 0), "H3": (4.0, 96.0, 0), "H4": (79.0, 96.0, 0), "H5": (145.5, 96.0, 0),
}

for _p in PARTS:
    _p["pos"] = PLACE.get(_p["ref"])
_missing = [p["ref"] for p in PARTS if p["pos"] is None]
assert not _missing, "Placement missing: %s" % _missing
_extra = set(PLACE) - {p["ref"] for p in PARTS}
assert not _extra, "Placement without part: %s" % sorted(_extra)
