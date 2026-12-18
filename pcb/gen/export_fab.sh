#!/bin/sh
# Generate the fabrication data from the current state (Gerber, drill files, BOM,
# assembly drawing, schematic PDF, renders). Run from the pcb/ folder.
K="${KICAD_CLI:-kicad-cli}"  # or set KICAD_CLI=/path/to/kicad-cli
set -e
cd "$(dirname "$0")/.."
rm -rf fabrication && mkdir -p fabrication/gerber
"$K" pcb export gerbers --layers "F.Cu,B.Cu,F.Mask,B.Mask,F.SilkS,B.SilkS,Edge.Cuts" -o fabrication/gerber/ THC.kicad_pcb >/dev/null
"$K" pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 -o fabrication/gerber/ THC.kicad_pcb >/dev/null
(cd fabrication/gerber && python -c "
import zipfile, os
z = zipfile.ZipFile('../THC_gerber.zip', 'w', zipfile.ZIP_DEFLATED)
[z.write(f) for f in sorted(os.listdir('.')) if not f.endswith('drl_map.gbr')]  # drill maps are for viewing only, not part of the fabrication ZIP
z.close()")
"$K" sch export bom --fields 'Reference,Value,Footprint,${QUANTITY}' --labels 'Reference,Value,Footprint,Qty' \
    --group-by Value,Footprint --ref-range-delimiter "" --exclude-dnp -o fabrication/THC_BOM.csv THC.kicad_sch >/dev/null
"$K" pcb export pdf --layers "F.SilkS,F.Fab,Edge.Cuts" --mode-single -o fabrication/THC_assembly.pdf THC.kicad_pcb >/dev/null
"$K" sch export pdf -o THC_schematic.pdf THC.kicad_sch >/dev/null
"$K" pcb render --side top --width 2400 --height 1650 --quality basic -o fabrication/THC_top.png THC.kicad_pcb >/dev/null 2>&1
"$K" pcb render --side bottom --width 2400 --height 1650 --quality basic -o fabrication/THC_bottom.png THC.kicad_pcb >/dev/null 2>&1
ls -la fabrication
