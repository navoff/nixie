#!/usr/bin/env python3
"""Extract enclosure reference geometry from KiCad; no print-ready dimensions."""
import json
from pathlib import Path

import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Circle, Rectangle, FancyBboxPatch
import pcbnew

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'output/enclosure-concepts'
MAIN = 'sch/retro_clock_rev_002/retro_clock_rev_002.kicad_pcb'
ADAPTER = 'sch/adapter_IN14_rev_102/adapter_IN14_rev_102.kicad_pcb'


def point(p):
    return [pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)]


def edges(board):
    # Use centerlines, not bounding boxes enlarged by Edge.Cuts stroke width.
    pts = [point(p) for d in board.GetDrawings()
           if d.GetLayer() == pcbnew.Edge_Cuts
           for p in (d.GetStart(), d.GetEnd())]
    return [min(p[0] for p in pts), min(p[1] for p in pts),
            max(p[0] for p in pts), max(p[1] for p in pts)]


def main():
    b = pcbnew.LoadBoard(str(ROOT / MAIN))
    a = pcbnew.LoadBoard(str(ROOT / ADAPTER))
    fs = {f.GetReference(): f for f in b.GetFootprints()}
    af = {f.GetReference(): f for f in a.GetFootprints()}
    x0, y0, x1, y1 = edges(b)
    ax0, ay0, ax1, ay1 = edges(a)

    def local(p):
        x, y = point(p)
        return [round(x-x0, 4), round(y-y0, 4)]

    tubes = []
    for ref in ('X4', 'X5', 'X6', 'X7'):
        # Match every adapter pin to the corresponding main-board socket pad.
        deltas = []
        for pad in fs[ref].Pads():
            conn, num = pad.GetNumber().split('.')
            ap = next(p for p in af[conn].Pads() if p.GetNumber() == num)
            p, q = point(pad.GetPosition()), point(ap.GetPosition())
            deltas.append([p[0]-q[0], p[1]-q[1]])
        dx, dy = deltas[0]
        assert all(abs(d[0]-dx) < 0.001 and abs(d[1]-dy) < 0.001
                   for d in deltas), 'Adapter rotation or pin mapping changed'
        cx, cy = point(af['HL1'].GetPosition())
        tubes.append({'ref': ref, 'center': [round(cx+dx-x0,4), round(cy+dy-y0,4)],
                      'adapter_rect': [round(ax0+dx-x0,4), round(ay0+dy-y0,4),
                                       round(ax1-ax0,4), round(ay1-ay0,4)]})
    holes = [{'ref': r, 'center': local(fs[r].GetPosition()),
              'drill': pcbnew.ToMM(next(iter(fs[r].Pads())).GetDrillSize().x)}
             for r in ('H1','H2','H3','H4')]
    controls = []
    for r in ('X1', 'SW1', 'SW2'):
        pts = [point(p) for d in fs[r].GraphicalItems()
               if d.GetLayer() == pcbnew.F_Fab and hasattr(d, 'GetStart')
               for p in (d.GetStart(), d.GetEnd())]
        controls.append({'ref': r, 'value': fs[r].GetValue(),
                         'anchor': local(fs[r].GetPosition()),
                         'fab_rect': [round(min(p[0] for p in pts)-x0,4),
                                      round(min(p[1] for p in pts)-y0,4),
                                      round(max(p[0] for p in pts)-min(p[0] for p in pts),4),
                                      round(max(p[1] for p in pts)-min(p[1] for p in pts),4)]})
    data = {'units': 'mm', 'sources': [MAIN, ADAPTER],
            'coordinates': 'KiCad top view; origin at min Edge.Cuts x,y; +y down',
            'pcb': {'width': round(x1-x0,4), 'depth': round(y1-y0,4),
                    'thickness': pcbnew.ToMM(b.GetDesignSettings().GetBoardThickness())},
            'holes': holes, 'tubes': tubes, 'controls': controls,
            'separator_pads': [local(fs[r].GetPosition()) for r in ('X2','X3')],
            'proposal_only': {'shell_width':148, 'shell_depth':54,
                              'pcb_offset_in_shell':[8,4]},
            'unknown': ['underside clearance', 'separator envelope',
                        'power plug envelope', 'control heights',
                        'button travel', 'printer and material']}
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'pcb-layout.json').write_text(json.dumps(data, ensure_ascii=False, indent=2)+'\n')

    fig, ax = plt.subplots(figsize=(13,7.2))
    proposal = data['proposal_only']
    ax.add_patch(FancyBboxPatch(tuple(-v for v in proposal['pcb_offset_in_shell']),
                               proposal['shell_width'], proposal['shell_depth'],
                               boxstyle='round,pad=0,rounding_size=4',
                               facecolor='#edf2ed',edgecolor='#4b6854',linestyle='--',linewidth=2))
    ax.add_patch(Rectangle((0,0),x1-x0,y1-y0,facecolor='#e0e6e9',edgecolor='#283744',lw=1.6))
    for t in tubes:
        x,y,w,h = t['adapter_rect']; cx,cy = t['center']
        ax.add_patch(Rectangle((x,y),w,h,facecolor='#a8c9b8',edgecolor='#4b6854'))
        # 19 mm is the footprint Fab circle, not a measured glass envelope.
        ax.add_patch(Circle((cx,cy),9.5,fill=False,edgecolor='#ad681c',lw=1.8))
        ax.plot(cx,cy,'+',color='#273442')
        ax.text(cx,cy+13,f"{t['ref']}\n({cx:g}; {cy:g})",ha='center',va='top',fontsize=9)
    for h in holes:
        x,y=h['center']; ax.add_patch(Circle((x,y),h['drill']/2,facecolor='white',edgecolor='#273442'))
        ax.text(x,y-3,h['ref'],ha='center',fontsize=9)
    for c in controls:
        x,y,w,h=c['fab_rect']; ax.add_patch(Rectangle((x,y),w,h,facecolor='#b4c6df',edgecolor='#345582'))
        ax.text(x+w/2,y+h+3,c['ref'],ha='center',fontsize=9)
    for p in data['separator_pads']:
        ax.plot(*p,'o',color='#aa6825',markersize=4)
    for l,r in zip(tubes,tubes[1:]):
        lx,rx=l['center'][0],r['center'][0]
        ax.annotate('',(lx,-7),(rx,-7),arrowprops={'arrowstyle':'<->','color':'#273442'})
        ax.text((lx+rx)/2,-8,f'{rx-lx:g}',ha='center',va='bottom')
    ax.annotate('',(0,-15),(132,-15),arrowprops={'arrowstyle':'<->'})
    ax.text(66,-16,'PCB: 132 mm',ha='center',va='bottom')
    ax.annotate('',(145,0),(145,47),arrowprops={'arrowstyle':'<->'})
    ax.text(148,23.5,'47 mm',rotation=90,ha='center',va='center')
    ax.set_title('Вариант C: компоновка по KiCad, вид со стороны компонентов',loc='left',pad=18,fontsize=15)
    ax.text(-8,69,'Пунктир показывает основание 148 × 54 мм в плане.\n'
            'Круги Ø19: контур F.Fab лампы, не размер отверстий. Синие контуры: F.Fab разъёма и кнопок.\n'
            'Оси KiCad направлены вправо и вниз. Передний край платы вверху, задний с кнопками внизу.',
            fontsize=10,va='top',linespacing=1.6)
    ax.set_xlim(-14,156); ax.set_ylim(84,-22); ax.set_aspect('equal'); ax.axis('off')
    fig.tight_layout()
    for ext in ('svg','png'):
        fig.savefig(OUT / f'pcb-layout.{ext}',dpi=180)
    print(json.dumps(data,ensure_ascii=False,indent=2))


if __name__ == '__main__':
    main()
