"""Render the parts list page of an assembly drawing from a KiCad board.

Usage: parts_list.py <board.kicad_pcb> <output.pdf>

Footprints are grouped by value and footprint name; footprints excluded from the BOM are skipped.
The page title is "<title> rev <rev> - parts list (top side)" from the board title block.

Needs the KiCad Python module (pcbnew) and reportlab, so run it with the Python that KiCad uses.
"""

import re
import sys
from collections import defaultdict

import pcbnew
from reportlab.lib import colors
from reportlab.lib.pagesizes import A4, landscape
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import mm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import Paragraph, SimpleDocTemplate, Table, TableStyle

FONT = '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'
FONT_BOLD = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'


def natural(ref):
    """Sort key that puts R2 before R10."""
    m = re.match(r'([A-Z]+)(\d+)', ref)
    return (m.group(1), int(m.group(2))) if m else (ref, 0)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.strip().splitlines()[2])
    src, dst = sys.argv[1:3]

    pdfmetrics.registerFont(TTFont('DV', FONT))
    pdfmetrics.registerFont(TTFont('DVB', FONT_BOLD))

    board = pcbnew.LoadBoard(src)
    title_block = board.GetTitleBlock()
    name = f'{title_block.GetTitle()} rev {title_block.GetRevision()}'

    groups = defaultdict(list)
    for fp in board.GetFootprints():
        if fp.IsExcludedFromBOM():
            continue
        key = (fp.GetValue(), fp.GetFPID().GetLibItemName().wx_str())
        groups[key].append(fp.GetReference())

    rows = sorted(groups.items(), key=lambda kv: natural(min(kv[1], key=natural)))
    cell = ParagraphStyle('c', fontName='DV', fontSize=8, leading=9.5)
    data = [['References', 'Qty', 'Value', 'Footprint']]
    for (value, fp_name), refs in rows:
        refs = sorted(refs, key=natural)
        data.append([Paragraph(', '.join(refs), cell), str(len(refs)), Paragraph(value, cell),
                     Paragraph(fp_name, cell)])
    data.append(['Total', str(sum(len(r) for r in groups.values())), '', ''])

    doc = SimpleDocTemplate(dst, pagesize=landscape(A4), leftMargin=12 * mm, rightMargin=12 * mm,
                            topMargin=8 * mm, bottomMargin=8 * mm,
                            title=f'{name} - parts list', author=title_block.GetCompany())
    table = Table(data, colWidths=[130 * mm, 12 * mm, 60 * mm, 71 * mm], repeatRows=1)
    table.setStyle(TableStyle([
        ('FONT', (0, 0), (-1, 0), 'DVB', 9),
        ('FONT', (0, 1), (-1, -1), 'DV', 8),
        ('FONT', (0, -1), (-1, -1), 'DVB', 8),
        ('LINEBELOW', (0, 0), (-1, 0), 0.8, colors.black),
        ('LINEABOVE', (0, -1), (-1, -1), 0.8, colors.black),
        ('ROWBACKGROUNDS', (0, 1), (-1, -2), [colors.white, colors.HexColor('#eeeeee')]),
        ('ALIGN', (1, 0), (1, -1), 'CENTER'),
        ('VALIGN', (0, 0), (-1, -1), 'MIDDLE'),
        ('TOPPADDING', (0, 0), (-1, -1), 1),
        ('BOTTOMPADDING', (0, 0), (-1, -1), 1),
    ]))
    head = ParagraphStyle('h', fontName='DVB', fontSize=12, leading=16)
    doc.build([Paragraph(f'{name} - parts list (top side)', head), table])


if __name__ == '__main__':
    main()
