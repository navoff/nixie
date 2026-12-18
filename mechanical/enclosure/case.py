"""Parametric fit prototype for the rev002 clock. Dimensions in millimetres."""
from itertools import combinations
import argparse
import json
from pathlib import Path

import cadquery as cq

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'output/enclosure-concepts'
layout = json.loads((OUT / 'pcb-layout.json').read_text())
pcb = layout['pcb']
plan = layout['proposal_only']
W, D = plan['shell_width'], plan['shell_depth']
dx, dy = plan['pcb_offset_in_shell']

# Measurements relative to the upper face of the main PCB.
ADAPTER_Z, TIP_Z, COMPONENT_Z, GLASS_D = 13.5, 71, 12.5, 18.3
# The first printed gauge confirmed 1.5 mm of button projection at rest.
GLASS_PLAY, TIP_GAP, DOT_D = 1.0, 9.0, 9.0
STEM_OUT, STEM_D, STEM_Z = 4.5, 3.4, 3.5
JACK_OUT, JACK_W, JACK_H = 4.65, 10.6, 11.5
# The 13 mm gauge had about 1.5 mm per side. Keep the larger CAD envelope
# above for collision checks until the actual jack width is measured.
JACK_GAP = 0.5
JACK_CUT_W = 13 - 2 * (1.5 - JACK_GAP)
WALL, BACK, FOOT, POST = 2.4, 1.8, 5, 5
LIGHT_STEPS = (2.4, 4.0, 4.8, 5.0, 5.6)
FLOOR = FOOT + WALL
Z = FLOOR + POST + pcb['thickness']
SEAM = Z - 1
CEILING = Z + max(ADAPTER_Z, COMPONENT_Z) + 2.5
TOP = CEILING + WALL
ARCH = Z + TIP_Z + TIP_GAP
REAR = dy + pcb['depth']
BORE = GLASS_D + 2 * GLASS_PLAY
FRAME_Y = dy + layout['tubes'][0]['center'][1] + 8
FRAME_FIX = [(x, FRAME_Y) for x in (8, W-8)]
FIX = [(x, y) for x in (4.25, W-4.25) for y in (11, D-10)]

# The center hole fit the M3 insert with 4 mm knurls and 5 mm length.
INSERT_GAUGE = (3.6, 3.7, 3.8)
PILOT = INSERT_GAUGE[1]
INSERT_OUT = ROOT / 'output/arch-inserts'
DIRECT_OUT = ROOT / 'output/arch-direct'
M3_GAUGE = (2.75, 2.85, 2.95)
DIRECT_D = M3_GAUGE[2]  # Best fit on the printed sample
GUIDE_GAP, GUIDE_HEIGHT = 0.16, 2.4


def hood_boss_diameter(inserts):
    return 7.0 if inserts else 6.6


def xy(point):
    # Looking from the front, KiCad X decreases to the right. CAD Y points back.
    x, y = point
    return W-dx-x, dy+y


lamps = [xy(t['center']) for t in layout['tubes']]
mounts = [xy(h['center']) for h in layout['holes']]
controls = {c['ref']: xy(c['anchor'])[0] for c in layout['controls']}
buttons = [controls['SW1'], controls['SW2']]
jack = controls['X1']
dot = xy([sum(axis)/2 for axis in zip(*layout['separator_pads'])])


def block(x, y, z, w, d, h, radius=0):
    part = cq.Workplane('XY').box(w, d, h, centered=False).translate((x, y, z))
    return part.edges('|Z').fillet(radius) if radius else part


def pin(x, y, z, diameter, length):
    return cq.Workplane('XY', origin=(x, y, z)).circle(diameter/2).extrude(length)


def cut_top(part, z, thickness):
    for x, y in lamps:
        part = part.cut(pin(x, y, z-1, BORE, thickness+2))
    return part.cut(pin(*dot, z-1, DOT_D, thickness+2))


def body(z, end, cavity_z, cavity_end):
    outside = block(0, 0, z, W, D, end-z, 4)
    inside = block(WALL, WALL, cavity_z, W-2*WALL, D-WALL-BACK,
                   cavity_end-cavity_z, 1.6)
    return outside.cut(inside)


def pocket(x, y, face, sign, diameter=PILOT):
    """Insertion face at z=face, sign points into the part."""
    origin = cq.Vector(x, y, face)
    axis = cq.Vector(0, 0, sign)
    # Leave space for displaced plastic, then clear the end of the screw.
    lead = cq.Solid.makeCone(diameter/2+0.25, diameter/2, 0.25, origin, axis)
    bore = cq.Solid.makeCylinder(diameter/2, 6.2, origin, axis)
    tail = cq.Solid.makeCylinder(1.75, 10, origin, axis)
    return bore.fuse(lead, tail).clean()


def direct_hole(x, y, face, sign, diameter=DIRECT_D):
    # M3x10 through the 1.6 mm PCB needs 8.4 mm of depth under the board.
    origin = cq.Vector(x, y, face)
    axis = cq.Vector(0, 0, sign)
    lead = cq.Solid.makeCone(diameter/2+0.35, diameter/2, 0.35, origin, axis)
    return cq.Solid.makeCylinder(diameter/2, 10, origin, axis).fuse(lead).clean()


def direct_gauge():
    coupon = block(0, 0, 0, 30, 24, 12, 1)
    coupon = coupon.cut(pin(0, 12, -1, 4, 14))
    for x, diameter in zip((5, 15, 25), M3_GAUGE):
        coupon = coupon.cut(direct_hole(x, 18, 12, -1, diameter))
        side = direct_hole(x, 0, 6, 1, diameter).rotate((0, 0, 6), (1, 0, 6), -90)
        coupon = coupon.cut(side)
    return coupon


def guides(tray, inserts):
    # The hood's existing walls locate X and the four screw bosses locate Y.
    radius = hood_boss_diameter(inserts) / 2
    y0 = FIX[0][1] + radius + GUIDE_GAP
    y1 = FIX[1][1] - radius - GUIDE_GAP
    width = 3.4
    inset = WALL + GUIDE_GAP
    for x in (inset, W-inset-width):
        foot_x = WALL-0.5 if x < W/2 else x
        rib = block(foot_x, y0, FLOOR, width+GUIDE_GAP+0.5, y1-y0, SEAM-FLOOR)
        tongue = block(x, y0, SEAM, width, y1-y0, GUIDE_HEIGHT)
        tray = tray.union(rib).union(tongue.edges('>Z').chamfer(0.5))
    return tray


def insert_gauge():
    # Left column from the marked end. Test both print directions.
    coupon = block(0, 0, 0, 30, 24, 12, 1)
    coupon = coupon.cut(pin(0, 12, -1, 4, 14))
    for x, diameter in zip((5, 15, 25), INSERT_GAUGE):
        coupon = coupon.cut(pocket(x, 18, 12, -1, diameter))
        side = pocket(x, 0, 6, 1, diameter).rotate((0, 0, 6), (1, 0, 6), -90)
        coupon = coupon.cut(side)
    return coupon


def bottom(inserts=False):
    tray = body(0, SEAM, FLOOR, SEAM+1)
    # A shallow arch under the floor leaves two wide feet.
    gap = block(18, -1, -6, W-36, D+2, FOOT+6).edges('|Y and >Z').fillet(4)
    tray = tray.cut(gap)
    for x, y in mounts:
        tray = tray.union(pin(x, y, FLOOR, 8 if inserts else 6.6, POST))
        hole = pocket(x, y, FLOOR+POST, -1) if inserts else direct_hole(x, y, FLOOR+POST, -1)
        tray = tray.cut(hole)
    for x, y in FIX:
        tray = tray.union(pin(x, y, FLOOR, 6.6, SEAM-FLOOR))
        tray = tray.cut(pin(x, y, -1, 3.4, SEAM+2)).cut(pin(x, y, -1, 6.5, 4.5))
    return guides(tray, inserts)


def light_gauge():
    # Print the wall upright, as on the hood. Keep labels off the test area.
    pitch, base, ledge = 22, 1.6, 8
    sample = block(0, -ledge, 0, pitch*len(LIGHT_STEPS), ledge+max(LIGHT_STEPS), base)
    for i, thickness in enumerate(LIGHT_STEPS):
        sample = sample.union(block(i*pitch, 0, base, pitch, thickness, 20))
        label = cq.Workplane('XY', origin=((i+0.5)*pitch, -ledge/2, base))
        sample = sample.union(label.text(f'{thickness:.1f}', 6, 0.6,
                                         font='DejaVu Sans', kind='bold', combine=False))
    return sample


def upper(inserts=False):
    shell = body(SEAM, TOP, SEAM-1, CEILING)
    shell = shell.edges('>Z').fillet(1.0)
    shell = cut_top(shell, CEILING, WALL)
    for x, y in FIX:
        shell = shell.union(pin(x, y, SEAM, hood_boss_diameter(inserts), CEILING-SEAM))
        hole = pocket(x, y, SEAM, 1) if inserts else direct_hole(x, y, SEAM, 1)
        shell = shell.cut(hole)
    for x, y in FRAME_FIX:
        shell = shell.cut(pin(x, y, CEILING-1, 3.4, WALL+2))
    # Slots are open to the joint so the hood can be lowered over the PCB.
    for x in buttons:
        slot = block(x-2.8, REAR, SEAM-1, 5.6, D-REAR+1, Z+STEM_Z+2.8-SEAM+1)
        shell = shell.cut(slot.edges('|Y and >Z').fillet(2.7))
    socket = block(jack-JACK_CUT_W/2, REAR, SEAM-1, JACK_CUT_W,
                   D-REAR+1, Z+JACK_H+JACK_GAP-SEAM+1)
    return shell.cut(socket.edges('|Y and >Z').fillet(0.5))


def frame(inserts=False):
    outer = block(3, FRAME_Y-6, TOP, W-6, 12, ARCH+8-TOP)
    inner = block(13, FRAME_Y-7, TOP-1, W-26, 14, ARCH-TOP+1)
    arch = outer.edges('|Y and >Z').fillet(19).cut(inner.edges('|Y and >Z').fillet(11))
    arch = arch.edges('|Z').fillet(0.8)
    for x, y in FRAME_FIX:
        hole = pocket(x, y, TOP, 1) if inserts else direct_hole(x, y, TOP, 1)
        arch = arch.cut(hole)
    return arch


def gauges(shell):
    plate = cut_top(block(dx, dy, 0, pcb['width'], 32, 1.2, 2), 0, 1.2)
    for x, y in mounts:
        plate = plate.cut(pin(x, y, -1, 3.5, 3))
    # A strip of the real wall. Two stops touch the board edge from behind.
    left, right = jack-13, max(buttons)+11
    strip = shell.intersect(block(left, D-BACK, SEAM, right-left, BACK, CEILING-SEAM))
    for x in (left, right-3):
        strip = strip.union(block(x, REAR, Z-1.6, 3, D-REAR, 1.6))
    return {'tube-fit': plate, 'rear-fit': strip}


def envelopes():
    board = block(dx, dy, Z-pcb['thickness'], pcb['width'], pcb['depth'], pcb['thickness'])
    for h in layout['holes']:
        board = board.cut(pin(*xy(h['center']), Z-3, h['drill'], 4))
    yield 'pcb', board, '#66865d'
    for t in layout['tubes']:
        x, y, w, d = t['adapter_rect']
        ax, ay = xy((x+w, y))
        yield t['ref'], block(ax, ay, Z+ADAPTER_Z-1.6, w, d, 1.6), '#537556'
        cx, cy = xy(t['center'])
        glass = pin(cx, cy, Z+ADAPTER_Z, GLASS_D, TIP_Z-ADAPTER_Z-5)
        glass = glass.edges('>Z').fillet(6).union(pin(cx, cy, Z+TIP_Z-6, 2.8, 6))
        yield t['ref']+'-glass', glass, '#df9451'
    yield 'separator', pin(*dot, Z, 7, 46), '#d57c42'
    yield 'X1', block(jack-JACK_W/2, REAR-10, Z, JACK_W, 10+JACK_OUT, JACK_H), '#303537'
    for ref, x in zip(('SW1', 'SW2'), buttons):
        stem = cq.Workplane('XZ', origin=(x, REAR+STEM_OUT, Z+STEM_Z))
        yield ref, stem.circle(STEM_D/2).extrude(STEM_OUT), '#303537'


def save_stl(name, part, destination):
    if name == 'hood':
        part = part.rotate((0, 0, 0), (1, 0, 0), 180)
    if name in ('frame', 'rear-fit'):
        part = part.rotate((0, 0, 0), (1, 0, 0), -90)
    box = part.val().BoundingBox()
    part = part.translate((-box.xmin, -box.ymin, -box.zmin))
    cq.exporters.export(part, str(destination / (name+'.stl')), tolerance=0.03, angularTolerance=0.1)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--inserts', action='store_true')
    inserts = parser.parse_args().inserts
    destination = INSERT_OUT if inserts else DIRECT_OUT
    destination.mkdir(parents=True, exist_ok=True)
    parts = {'tray': bottom(inserts), 'hood': upper(inserts), 'frame': frame(inserts)}
    test = {'insert-fit': insert_gauge()} if inserts else gauges(parts['hood'])
    test['light-fit'] = light_gauge()
    if not inserts:
        test['m3-fit'] = direct_gauge()
    # Test the guide against the hood of the matching variant.
    test['guide-fit'] = parts['tray'].intersect(block(0, 0, FLOOR-1.6, 8, D, 20))
    refs = list(envelopes())
    for name, part in {**parts, **test}.items():
        if len(part.solids().vals()) != 1 or not part.val().isValid():
            raise ValueError(f'Invalid part {name}')
    for (a, pa), (b, pb) in combinations(parts.items(), 2):
        if pa.val().intersect(pb.val()).Volume() > 1e-5:
            raise ValueError(f'Interference between {a} and {b}')
    for name, part in parts.items():
        for ref, shape, _ in refs:
            if part.val().intersect(shape.val()).Volume() > 1e-5:
                raise ValueError(f'Interference between {name} and {ref}')
    assembly = cq.Assembly(name='Nixie')
    for name, part in parts.items():
        assembly.add(part, name=name, color=cq.Color(0.20, 0.34, 0.26))
    assembly.save(str(destination / 'case.step'))
    for ref, shape, color in refs:
        rgb = [int(color[i:i+2], 16)/255 for i in (1, 3, 5)]
        assembly.add(shape, name=ref, color=cq.Color(*rgb))
    assembly.save(str(destination / 'fit-check.step'))
    for name, part in {**parts, **test}.items():
        save_stl(name, part, destination)
    print(f'Case {W} x {D} x {ARCH+8:g} mm, top {TOP:g}, opening {BORE:g}')
    print(f'Button projection {REAR+STEM_OUT-D:g} mm, jack cutout {JACK_CUT_W:g} mm wide')
    print(f'Checked {len(parts)} parts against {len(refs)} reference solids')


if __name__ == '__main__':
    main()
