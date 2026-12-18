"""
Generates board_explained.html — the illustrated beginner's explanation of the board.
Board map from the real part positions (fp_boxes.json, exported from THC.kicad_pcb).
Usage: python gen/gen_explainer.py <fp_boxes.json> <output.html>
"""
import html
import json
import os
import sys

sys.path.insert(0, os.path.dirname(__file__))
import design  # noqa: E402

E = html.escape
boxes = json.load(open(sys.argv[1], encoding="utf-8"))

# ------------------------------------------------------------------ blocks
BLOCKS = [
    ("versorgung", "Power supply", "--b1",
     "Turns the 24 V of the machine into clean 5 V for the whole board.",
     "A power supply in miniature. A switching regulator (U1) works like a tap that is turned on and off very fast, with a "
     "buffer tank behind it: it passes on just enough energy that exactly 5 V comes out at the back, and it hardly gets warm doing so. "
     "It accepts 6.5 to 36 V at the input. In front of it sit a resettable fuse and a diode that blocks if the wires are "
     "connected the wrong way round.",
     "Without 5 V the green LED is off and the switch passes nothing through at all — then the Z axis stops too. "
     "That is why the board runs off the machine's power supply: when the machine is on, the THC is powered too."),
    ("gehirn", "Brain (ESP32)", "--b2",
     "The microcontroller: measures, calculates and decides 200 times per second whether the torch has to go up or down.",
     "The ESP32 board is a small ready-made computer with a USB port. It plugs into two socket strips and can be swapped without "
     "soldering. Its inputs and outputs only tolerate 3.3 V — that is why all signals reach it through adapters (level shifters, optocouplers).",
     "If the program crashes, a watchdog (task watchdog) restarts the ESP32 after 1 s. During the restart a "
     "resistor pulls the switch to FluidNC automatically — the machine keeps control of Z."),
    ("pegel", "Level shifters", "--b3",
     "Translate the 5 V step signals of the Corgi to 3.3 V so the ESP32 can count along.",
     "Each pair of resistors forms a voltage divider — like two water slides one after the other: at the junction ⅔ of the height is left. "
     "5 V × 20 kΩ / (10 kΩ + 20 kΩ) = 3.3 V. The original line carries on unchanged to the switch; the divider only “listens in”.",
     "If a divider is missing, the ESP32 does not see the steps and loses track of the Z position — it would then not "
     "switch over in the first place (plausibility check)."),
    ("weiche", "Switch (multiplexer)", "--b4",
     "Decides who controls the Z motor: FluidNC (normal case) or the THC (during the cut).",
     "The 74ACT157 chip is an electronic changeover switch, like a railway point with two tracks: input A comes from the Corgi, input B "
     "from the ESP32. A control line (SELECT) sets the switch. A 10 kΩ resistor pulls it like a spring into the default position "
     "“FluidNC” as soon as the ESP32 says nothing. Through R14 the ESP32 reads back whether the switch really changed over. "
     "Two more resistors (R15, R30) hold the ESP32 inputs of the switch at a fixed level while the ESP32 is starting up.",
     "This is the most important safety feature: ESP32 off, crashed or unplugged → switch is on FluidNC, the machine moves Z "
     "quite normally. Without the THC function, but without danger."),
    ("eingaenge", "Signal inputs", "--b5",
     "Bring “enable THC” (M62/M63) and “arc is on” (Arc OK) safely onto the board.",
     "Optocouplers (PC817) are small light barriers in one package: current makes an LED light up, and the light switches a "
     "phototransistor on the other side. There is no wire between the two sides — noise and foreign grounds stay outside. "
     "The Arc OK contact in the plasma cutter lets current through two LEDs in series: one reports to the ESP32, one to the Corgi.",
     "If a signal drops out, the THC does not regulate (enable missing) or goes into retract (arc gone). FluidNC raises "
     "an alarm on its own when the arc is lost."),
    ("torch", "Torch start", "--b6",
     "Closes the start contact of the plasma cutter on command from FluidNC (M3) — and only then.",
     "Hypertherm requires a potential-free contact, i.e. a switch without a voltage of its own. It is provided by a "
     "solid-state relay (PhotoMOS, U7): inside, an LED that turns on two MOSFET transistors — a switch with no moving parts "
     "and no contact wear. In front of it sits a small time filter: capacitor C6 first has to charge through R20 "
     "before current flows through the red LED and the PhotoMOS. Short spikes while the Corgi powers up are not enough for that. "
     "R21 discharges the capacitor again. The E-stop is wired directly into the line to the plasma cutter.",
     "Without an active signal from the Corgi the contact stays open: Corgi off, cable off or restart → no firing. "
     "The E-stop in the start line switches the torch off independently of the board."),
    ("mess", "Measurement side (isolated)", "--b7",
     "Measures the arc voltage — electrically completely separated from the rest of the board.",
     "The plasma cutter supplies the arc voltage divided by 50 (e.g. 130 V → 2.6 V). But this line is tied to the arc circuit "
     "and must never be connected to the ground of the CNC. That is why the measurement island at the bottom right has a world of its own: its own ground (GND_ISO), "
     "its own supply through a mini transformer (U8, isolated DC/DC converter with 3.6 mm clearance between input and output) "
     "and a data isolator (U10) that passes the readings "
     "magnetically/capacitively across an isolation barrier. The ADS1115 module is the actual “voltmeter”: "
     "it converts voltage into numbers (16 bits).",
     "Without a reading the THC goes into HOLD (freeze height). The isolation protects the whole controller if something "
     "goes wrong on the plasma side."),
    ("bedien", "Control panel connector", "--b8",
     "Connects the display and rotary knob in the enclosure lid through a ribbon cable.",
     "A 10-pin boxed header (keyed so it cannot be plugged in the wrong way). Three 10 kΩ resistors make sure the rotary knob lines "
     "have a clean idle level, even over a longer cable.",
     "Without the control panel the THC keeps running with the saved settings; only display and adjustment are missing."),
    ("klemmen", "Wire terminals", "--b9",
     "This is where the cables to the Corgi, Z driver, plasma cutter and E-stop end.",
     "Screw terminals with 5.08 mm pitch. Left and bottom everything towards the control cabinet, right everything towards the plasma cutter — "
     "the way the cables arrive in the enclosure.",
     "The pinout of every terminal is in the silkscreen and in the wiring atlas."),
]
GROUP_TO_BLOCK = {"Versorgung": "versorgung", "ESP32": "gehirn", "Pegelwandler": "pegel", "Multiplexer": "weiche",
                  "Enable": "eingaenge", "Arc-OK": "eingaenge", "Torch-Start": "torch", "Messseite": "mess",
                  "Bedienteil": "bedien", "Anschlüsse": "klemmen"}

ROLE = {
    "X1": "Terminal for 24 V from the machine power supply",
    "F1": "Resettable fuse: goes high-resistance on a short, conducts again after cooling down",
    "D1": "Reverse polarity protection: diode as a one-way street — wired the wrong way round, nothing flows",
    "C1": "Electrolytic as a buffer in front of the regulator (catches voltage dips)",
    "U1": "Switching regulator TSR 1-2450: 24 V → 5 V (same package style as a 7805, but hardly gets warm, accepts up to 36 V)",
    "C2": "Electrolytic: smooths the 5 V", "C3": "Ceramic cap: filters fast noise on the 5 V",
    "C4": "Large electrolytic close to the ESP32: supplies current peaks (the ESP32 briefly draws a lot)",
    "R1": "Series resistor for the green LED (limits the current to ~3 mA)",
    "D3": "Green LED: “5 V present”",
    "J1": "Socket strip for the left ESP32 pin row",
    "J2": "Socket strip right row (boards with 25.4 mm row spacing)",
    "J3": "Alternative right row (boards with 22.86 mm) — fit only J2 or J3",
    "R2": "Divider top, Z-STEP", "R3": "Divider bottom, Z-STEP", "R4": "Divider top, Z-DIR", "R5": "Divider bottom, Z-DIR",
    "R6": "Divider top, X-STEP (corner detection)", "R7": "Divider bottom, X-STEP",
    "R8": "Divider top, Y-STEP (corner detection)", "R9": "Divider bottom, Y-STEP",
    "U2": "The switch chip 74ACT157 (4 switches in one package, 2 are used)",
    "C5": "Decoupling capacitor: small energy store right at the chip against voltage dips when switching",
    "R10": "33 Ω in the STEP line to the driver: damps ringing on the cable",
    "R11": "33 Ω in the DIR line to the driver",
    "R12": "1 kΩ between ESP32 and switch control (protection)",
    "R13": "10 kΩ “return spring”: pulls the switch to FluidNC when the ESP32 is silent",
    "R14": "1 kΩ feedback line: the ESP32 checks whether the switch really changed over",
    "R15": "47 kΩ pulldown: keeps the THC step input of the switch quiet while the ESP32 is starting up",
    "R30": "47 kΩ pulldown: keeps the THC direction input of the switch quiet while the ESP32 is starting up",
    "R16": "Series resistor for the optocoupler LED (5 V → ~8 mA)",
    "U4": "Optocoupler “enable THC” (M62/M63)",
    "R17": "Pull-up: holds the ESP32 input at 3.3 V while the optocoupler is not switching",
    "R18": "180 Ω: limits the current in the Arc OK loop to ~14 mA — even with a short in the cable",
    "U5": "Optocoupler “arc is on” → ESP32", "U6": "Optocoupler “arc is on” → Corgi",
    "R19": "Pull-up for the Arc OK input of the ESP32",
    "R20": "150 Ω: charges the start filter C6 and limits the LED current (~8 mA)",
    "C6": "100 µF start filter: current only flows after ~15 ms of continuous signal — spikes do not fire the torch",
    "R21": "4.7 kΩ: discharges C6 so that the filter works again after switching off",
    "D11": "Red LED: “torch start active” (in series with the PhotoMOS LED)",
    "U7": "PhotoMOS solid-state relay TLP222A: potential-free switch for the start circuit of the plasma cutter",
    "X7": "Terminal for the divided arc voltage (CPC 6/5, shielded cable)",
    "R24": "100 kΩ 1 %: upper half of the 2:1 divider", "R25": "100 kΩ 1 %: lower half of the 2:1 divider",
    "C9": "10 nF: low-pass, smooths plasma spikes",
    "U8": "Isolated DC/DC converter TMA 0505S: mini transformer, transfers energy across the isolation barrier (1000 V)",
    "C10": "Decoupling cap at the DC/DC input", "C11": "Buffer electrolytic after the DC/DC",
    "U9": "3.3 V voltage regulator for the measurement side (keeps the voltage stable)",
    "C12": "Electrolytic at the regulator output (needed for regulator stability)", "C13": "Decoupling cap for the ADC module",
    "U10": "I²C isolator ISO1540: passes the measurement data across the barrier without a wire connection",
    "C14": "Decoupling cap isolator (measurement side)", "C15": "Decoupling cap isolator (ESP32 side)",
    "R26": "Pull-up I²C data line (measurement side)", "R27": "Pull-up I²C clock line (measurement side)",
    "R28": "Pull-up I²C data line (ESP32 side)", "R29": "Pull-up I²C clock line (ESP32 side)",
    "J4": "Socket for the ADS1115 module (the actual voltmeter, 16 bits)",
    "J5": "Boxed header for the ribbon cable to the control panel",
    "R32": "Pull-up rotary knob track A", "R33": "Pull-up rotary knob track B", "R34": "Pull-up rotary knob push button",
    "X2": "Terminal: step signals from the Corgi (Z, optional X/Y)",
    "X3": "Terminal: control signals from/to the Corgi (enable, torch start, Arc OK)",
    "X4": "Terminal: output to the Z stepper driver",
    "X5": "Terminal: plasma cutter (start contact CPC 3/4 — E-stop NC contact in CPC 3, Arc OK CPC 12/14)",
}

parts_by_block = {b[0]: [] for b in BLOCKS}
part_block = {}
for p in design.PARTS:
    if p["ref"].startswith("H"):
        continue
    blk = GROUP_TO_BLOCK[p["grp"]]
    if p["ref"] == "X1":
        blk = "versorgung"
    if p["ref"] == "X7":
        blk = "mess"
    part_block[p["ref"]] = blk
    parts_by_block[blk].append(p["ref"])
missing = [r for r in part_block if r not in ROLE]
assert not missing, "Role missing: %s" % missing

# ------------------------------------------------------------------ board map (SVG)
W, H = design.BOARD_W, design.BOARD_H
svg = ['<svg id="board" viewBox="-2 -2 %.0f %.0f" role="img" aria-label="Board from above, parts coloured by function block">' % (W + 4, H + 4)]
svg.append('<rect x="0" y="0" width="%.0f" height="%.0f" rx="2" class="pcb"/>' % (W, H))
svg.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="isozone"/>' %
           (design.MOAT_X[1], design.MOAT_Y[1], W - design.MOAT_X[1], H - design.MOAT_Y[1]))
svg.append('<path d="M%.1f %.1f V%.1f M%.1f %.1f H%.1f" class="moat"/>' %
           (design.ISO_X, design.ISO_Y, H, design.ISO_X, design.ISO_Y, W))
for ref in ["H1", "H2", "H3", "H4", "H5"]:
    b = boxes[ref]
    svg.append('<circle cx="%.1f" cy="%.1f" r="1.6" class="hole"/>' % (b["x"] + b["w"] / 2, b["y"] + b["h"] / 2))
# large parts first, small ones on top
order = sorted(part_block, key=lambda r: -(boxes[r]["w"] * boxes[r]["h"]))
for ref in order:
    b = boxes[ref]
    blk = part_block[ref]
    pad = 0.35
    svg.append('<g class="part" data-block="%s" data-ref="%s" tabindex="-1"><title>%s — %s</title>'
               '<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" rx="0.8" style="--c:var(%s)"/>'
               % (blk, ref, ref, E(ROLE[ref]), b["x"] + pad, b["y"] + pad, b["w"] - 2 * pad, b["h"] - 2 * pad,
                  dict((x[0], x[2]) for x in BLOCKS)[blk]))
    fs = 1.9 if min(b["w"], b["h"]) > 5 else 1.4
    svg.append('<text x="%.2f" y="%.2f" font-size="%.1f">%s</text></g>' % (b["x"] + b["w"] / 2, b["y"] + b["h"] / 2 + fs * 0.35, fs, ref))
svg.append('<text x="%.1f" y="%.1f" class="zonelabel">ISOLATED MEASUREMENT ISLAND</text>' % (design.MOAT_X[1] + 1.5, H - 1.5))
svg.append('<text x="1.5" y="-0.4" class="edge">← control cabinet</text>')
svg.append('<text x="%.1f" y="-0.4" class="edge" text-anchor="end">plasma cutter →</text>' % W)
svg.append("</svg>")
board_svg = "\n".join(svg)

data = {b[0]: dict(title=b[1], color=b[2], short=b[3], text=b[4], fail=b[5],
                   parts=[[r, ROLE[r], boxes[r]["val"]] for r in parts_by_block[b[0]]]) for b in BLOCKS}
chips = "".join('<button type="button" class="chip" data-block="%s" style="--c:var(%s)"><span class="sw"></span>%s'
                '<span class="n">%d</span></button>' % (b[0], b[2], E(b[1]), len(parts_by_block[b[0]])) for b in BLOCKS)
total = len(part_block)

template = open(os.path.join(os.path.dirname(__file__), "explainer_template.html.in"), encoding="utf-8").read()
out = (template.replace("{{BOARD_SVG}}", board_svg).replace("{{CHIPS}}", chips)
       .replace("{{DATA}}", json.dumps(data, ensure_ascii=False)).replace("{{TOTAL}}", str(total)))
open(sys.argv[2], "w", encoding="utf-8").write(out)
print("written:", sys.argv[2], "parts:", total)
