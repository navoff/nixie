#!/bin/bash

# Rebuild the PDFs in sch/ from the KiCad projects:
#   nixie_schematics.pdf             - all schematics, clock board first, then the tube adapters
#   retro_clock_rev_002_assembly.pdf - assembly drawing of the clock board and its parts list
#
# Needs kicad-cli, pdfunite (poppler-utils) and a Python with the KiCad pcbnew module and
# reportlab. Set KICAD_PYTHON if that is not /usr/bin/python3.

set -e

cd "$(dirname "$0")"

python=${KICAD_PYTHON:-/usr/bin/python3}
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

projects="retro_clock_rev_002 adapter_IN14_rev_102 adapter_IN8_rev_102 adapter_IN8-2_rev_102"

pages=()
for p in $projects; do
    kicad-cli sch export pdf -o "$tmp/$p.pdf" "$p/$p.kicad_sch"
    pages+=("$tmp/$p.pdf")
done
pdfunite "${pages[@]}" nixie_schematics.pdf
echo "Written nixie_schematics.pdf"

# Reference designators are ${REFERENCE} texts on F.Fab, so the fab layer plus the outline gives
# the placement drawing; the border and title block come from the board title block
board=retro_clock_rev_002/retro_clock_rev_002.kicad_pcb
kicad-cli pcb export pdf --mode-single -l F.Fab,Edge.Cuts --black-and-white --scale 2 \
    --include-border-title -o "$tmp/drawing.pdf" "$board"
"$python" tools/parts_list.py "$board" "$tmp/parts_list.pdf"
pdfunite "$tmp/drawing.pdf" "$tmp/parts_list.pdf" retro_clock_rev_002_assembly.pdf
echo "Written retro_clock_rev_002_assembly.pdf"
