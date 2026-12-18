#!/bin/sh
# Fertigungsdaten aus dem aktuellen Stand erzeugen (Gerber, Bohrdaten, Stückliste,
# Bestückungsplan, Schaltplan-PDF, Ansichten). Aufruf aus dem Ordner pcb/.
K="${KICAD_CLI:-kicad-cli}"  # oder KICAD_CLI=/pfad/zu/kicad-cli setzen
set -e
cd "$(dirname "$0")/.."
rm -rf fertigung && mkdir -p fertigung/gerber
"$K" pcb export gerbers --layers "F.Cu,B.Cu,F.Mask,B.Mask,F.SilkS,B.SilkS,Edge.Cuts" -o fertigung/gerber/ THC.kicad_pcb >/dev/null
"$K" pcb export drill --format excellon --excellon-separate-th --generate-map --map-format gerberx2 -o fertigung/gerber/ THC.kicad_pcb >/dev/null
(cd fertigung/gerber && python -c "
import zipfile, os
z = zipfile.ZipFile('../THC_gerber.zip', 'w', zipfile.ZIP_DEFLATED)
[z.write(f) for f in sorted(os.listdir('.')) if not f.endswith('drl_map.gbr')]  # Bohrpläne nur zur Ansicht, nicht ins Fertigungs-ZIP
z.close()")
"$K" sch export bom --fields 'Reference,Value,Footprint,${QUANTITY}' --labels 'Referenz,Wert,Footprint,Menge' \
    --group-by Value,Footprint --ref-range-delimiter "" --exclude-dnp -o fertigung/THC_BOM.csv THC.kicad_sch >/dev/null
"$K" pcb export pdf --layers "F.SilkS,F.Fab,Edge.Cuts" --mode-single -o fertigung/THC_Bestueckung.pdf THC.kicad_pcb >/dev/null
"$K" sch export pdf -o THC_Schaltplan.pdf THC.kicad_sch >/dev/null
"$K" pcb render --side top --width 2400 --height 1650 --quality basic -o fertigung/THC_top.png THC.kicad_pcb >/dev/null 2>&1
"$K" pcb render --side bottom --width 2400 --height 1650 --quality basic -o fertigung/THC_bottom.png THC.kicad_pcb >/dev/null 2>&1
ls -la fertigung
