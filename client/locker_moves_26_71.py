"""
Emotes and ways to move. A key is a time in seconds and a pose; between keys the client and the launcher glide (Catmull-Rom).

Words of a pose, all in degrees or pixels, 0 when left out:
  up, left, front          the whole body is moved
  flip, turn, roll         ... and turned: forwards, to its right, to its left. mid=1: about its middle and not its feet
  lean, twist, side        the upper body: forwards, to its right, to its left
  look=(down, right, tilt) the head
  ra, la =(forward, inward, outward)   an arm: raised to the front (90 level, 180 up), then turned towards the middle, then lifted sideways
  rl, ll =(forward, turn, outward)     a leg
"""
import math

EMOTES, WALKS = [], []
# the moment that says the most, for a still picture: percent of the length
BEST = {'Take the L': 19, 'Dab': 40, 'Wave': 28, 'Robot': 34, 'Backflip': 26, 'Jumping jacks': 50, 'Facepalm': 40, 'Salute': 40, 'Griddy': 83, 'Victory': 24, 'Cartwheel': 30, 'Point': 30, 'Chicken': 0, 'Push-ups': 0, 'Headspin': 10, 'Kick dance': 0}
LOOP, MOVES, KEEP_HEAD, PROP = 1, 2, 4, 8


def key(t, up=0, left=0, front=0, flip=0, turn=0, roll=0, lean=0, twist=0, side=0, look=(0, 0, 0), ra=(0, 0, 0), la=(0, 0, 0), rl=(0, 0, 0), ll=(0, 0, 0), mid=0):
    p = [left, up, front, flip, turn, roll, lean, twist, side, look[0], look[1], look[2], -ra[0], -ra[1], ra[2], -la[0], la[1], -la[2], -rl[0], rl[1], rl[2], -ll[0], -ll[1], -ll[2]]
    if mid:
        from locker_kit_26_71 import rot
        r = rot((p[3], -p[4], -p[5]))
        for i in range(3):
            p[i] -= r[i][1] * 15 - (15 if i == 1 else 0)
    return t, p


def other(k, t):
    """The same pose seen in a mirror, at another time."""
    p = list(k[1])
    q = [-p[0], p[1], p[2], p[3], -p[4], -p[5], p[6], -p[7], -p[8], p[9], -p[10], -p[11]]
    q += [p[15], -p[16], -p[17], p[12], -p[13], -p[14], p[21], -p[22], -p[23], p[18], -p[19], -p[20]]
    return t, q


def emote(name, tip, keys, length, flags=LOOP, fx='', lead=0.18):
    """length: how long once around takes. Without LOOP it ends there."""
    EMOTES.append(dict(name=name, tip=tip, keys=keys, length=length, flags=flags, fx=fx, lead=lead, best=BEST.get(name, 45)))


def mirrored(first, half):
    return first + [other(k, k[0] + half) for k in first]


def emotes():
    # 1
    L = (152, 34, -4)                                          # the hand at the forehead
    kick = [key(0.0, up=0.2, side=4, look=(-6, 0, -6), ra=L, la=(0, 0, 14), rl=(0, 0, 2), ll=(4, 0, 6)),
            key(0.17, up=2.2, side=9, look=(-8, 0, -12), ra=L, la=(-14, 0, 34), rl=(0, 0, 0), ll=(34, 0, 30)),
            key(0.34, up=0.2, side=2, look=(-6, 0, 0), ra=L, la=(0, 0, 16), rl=(2, 0, 4), ll=(6, 0, 4))]
    back = [(t, [-p[0], p[1], p[2], p[3], -p[4], -p[5], p[6], -p[7], -p[8], p[9], -p[10], -p[11]] + [p[12], p[13], p[14], p[15] * -1, p[16], p[17]] + other((0, p), 0)[1][18:]) for t, p in kick]
    emote('Take the L', 'The one everybody knows', kick + [(t + 0.45, p) for t, p in back], 0.90, fx='L')
    # 2
    fl = [key(0.0, left=1.2, side=-7, ra=(18, 0, -26), la=(18, 0, 44), rl=(0, 0, 8), ll=(0, 0, 2), look=(0, 0, 4)),
          key(0.24, left=-1.2, side=7, ra=(-20, 0, 44), la=(-20, 0, -26), rl=(0, 0, 2), ll=(0, 0, 8), look=(0, 0, -4)),
          key(0.48, left=1.2, side=-7, ra=(-20, 0, -26), la=(-20, 0, 44), rl=(0, 0, 8), ll=(0, 0, 2), look=(0, 0, 4)),
          key(0.72, left=-1.2, side=7, ra=(18, 0, 44), la=(18, 0, -26), rl=(0, 0, 2), ll=(0, 0, 8), look=(0, 0, -4))]
    emote('Floss', 'Faster than you think', fl, 0.96, fx='Music')
    # 3
    emote('Dab', 'Short and proud', [key(0.0), key(0.16, lean=6, twist=-10, ra=(60, 20, 30), la=(40, 0, 50)),
          key(0.32, lean=14, twist=18, side=8, look=(30, 34, 6), ra=(128, 62, 4), la=(128, -46, 30), rl=(0, 0, 9), ll=(6, 0, 9)),
          key(1.15, lean=15, twist=19, side=8, look=(32, 34, 6), ra=(128, 62, 4), la=(128, -46, 30), rl=(0, 0, 9), ll=(6, 0, 9)), key(1.45)], 1.5, 0)
    # 4
    emote('Wave', 'Hello over there', [key(0.0), key(0.25, side=3, look=(-4, 0, -6), ra=(8, 0, 128), la=(4, 0, 6)), key(0.45, side=3, look=(-4, 0, -6), ra=(8, 0, 162)), key(0.65, side=3, look=(-4, 0, -6), ra=(8, 0, 126)),
          key(0.85, side=3, look=(-4, 0, -6), ra=(8, 0, 162)), key(1.05, side=3, look=(-4, 0, -6), ra=(8, 0, 126)), key(1.25, side=3, look=(-4, 0, -6), ra=(8, 0, 160)), key(1.6)], 1.65, 0)
    # 5
    emote('Clap', 'Well played', [key(0.0, lean=3, look=(4, 0, 0), ra=(78, 8, 6), la=(78, 8, 6)), key(0.16, lean=5, look=(8, 0, 0), ra=(80, 36, 0), la=(80, 36, 0), up=0.3), key(0.32, lean=3, look=(4, 0, 0), ra=(78, 8, 6), la=(78, 8, 6))], 0.36)
    # 6
    r1 = [key(0.0, ra=(90, 0, 4), la=(0, 0, 4), look=(0, 35, 0), twist=12), key(0.34, ra=(90, 0, 4), la=(0, 0, 4), look=(0, 35, 0), twist=12), key(0.42, ra=(90, 0, 80), la=(90, 0, 4), look=(0, 0, 0)),
          key(0.78, ra=(90, 0, 80), la=(90, 0, 4), look=(0, 0, 0)), key(0.86, ra=(0, 0, 4), la=(170, 0, 4), look=(0, -35, 0), twist=-12, rl=(18, 0, 0)), key(1.22, ra=(0, 0, 4), la=(170, 0, 4), look=(0, -35, 0), twist=-12, rl=(18, 0, 0)),
          key(1.30, ra=(90, 0, 4), la=(90, 0, 80), look=(20, 0, 0), lean=20), key(1.66, ra=(90, 0, 4), la=(90, 0, 80), look=(20, 0, 0), lean=20)]
    emote('Robot', 'Beep. Boop.', r1, 1.74, fx='')
    # 7
    emote('Backflip', 'Lands on its feet, always', [key(0.0), key(0.22, up=-0.4, lean=24, look=(-16, 0, 0), ra=(-50, 0, 10), la=(-50, 0, 10), rl=(14, 0, 0), ll=(14, 0, 0), mid=1),
          key(0.36, up=9, flip=-40, lean=-10, ra=(175, 0, -6), la=(175, 0, -6), mid=1), key(0.50, up=19, flip=-140, lean=20, ra=(120, 0, 10), la=(120, 0, 10), rl=(70, 0, 4), ll=(70, 0, 4), mid=1),
          key(0.64, up=20, flip=-235, lean=20, ra=(90, 0, 14), la=(90, 0, 14), rl=(70, 0, 4), ll=(70, 0, 4), mid=1), key(0.80, up=6, flip=-335, ra=(60, 0, 30), la=(60, 0, 30), rl=(12, 0, 4), ll=(12, 0, 4), mid=1),
          key(0.90, up=-0.3, flip=-360, lean=22, look=(-14, 0, 0), ra=(70, 0, 30), la=(70, 0, 30), rl=(8, 0, 6), ll=(8, 0, 6), mid=1), key(1.25, flip=-360, ra=(165, 0, -26), la=(165, 0, -26), look=(-10, 0, 0), mid=1),
          key(1.7, flip=-360, ra=(165, 0, -26), la=(165, 0, -26), look=(-10, 0, 0), mid=1), key(2.0, flip=-360, mid=1)], 2.05, 0)
    # 8
    emote('Headbang', 'Louder!', [key(0.0, lean=8, look=(-24, 0, 0), ra=(100, 24, 14), la=(-8, 0, 16), rl=(0, 0, 7), ll=(10, 0, 9)), key(0.17, lean=26, look=(46, 0, 0), ra=(78, 24, 14), la=(-8, 0, 16), rl=(0, 0, 7), ll=(10, 0, 9))], 0.36, fx='Music')
    # 9
    emote('Jumping jacks', 'Ten more', [key(0.0, ra=(0, 0, 5), la=(0, 0, 5)), key(0.14, up=3.4, ra=(0, 0, 90), la=(0, 0, 90), rl=(0, 0, 14), ll=(0, 0, 14)), key(0.28, ra=(0, 0, 166), la=(0, 0, 166), rl=(0, 0, 26), ll=(0, 0, 26), up=-1.0),
          key(0.42, up=3.4, ra=(0, 0, 90), la=(0, 0, 90), rl=(0, 0, 14), ll=(0, 0, 14))], 0.56)
    # 10
    emote('Push-ups', 'One hand? Another day', [key(0.0, flip=72, up=1.5, front=-12, look=(-52, 0, 0), ra=(74, 0, 8), la=(74, 0, 8)), key(0.42, flip=86, up=2.2, front=-12, look=(-58, 0, 0), ra=(22, 0, 70), la=(22, 0, 70)),
          key(0.84, flip=72, up=1.5, front=-12, look=(-52, 0, 0), ra=(74, 0, 8), la=(74, 0, 8))], 0.95)
    # 11
    sit = dict(up=-10, rl=(84, 0, 9), ll=(84, 0, 9), ra=(-28, 0, 16), la=(-28, 0, 16), lean=-12)
    emote('Sit down', 'A short break', [key(0.0, look=(6, 8, 0), **sit), key(1.6, look=(2, -10, 3), **{**sit, 'lean': -14}), key(3.2, look=(8, -2, -3), **{**sit, 'lean': -11})], 4.8, lead=0.35)
    # 12
    nap = dict(flip=-90, up=2.2, front=13)
    emote('Sleep', 'Do not disturb', [key(0.0, look=(0, 0, 0), ra=(8, 30, 6), la=(8, 30, 6), rl=(0, 0, 3), ll=(0, 0, 3), **nap), key(1.5, look=(3, 0, 0), lean=2, ra=(13, 30, 8), la=(13, 30, 8), rl=(0, 0, 3), ll=(0, 0, 3), **nap)], 3.0, fx='Zzz', lead=0.45)
    # 13
    fp = dict(ra=(133, 36, -4), la=(0, 0, 6), lean=10, look=(26, -6, 0))
    emote('Facepalm', 'Really?', [key(0.0), key(0.30, **fp), key(0.75, **{**fp, 'look': (28, 10, 0)}), key(1.0, **{**fp, 'look': (28, -14, 0)}), key(1.25, **{**fp, 'look': (28, 10, 0)}), key(1.7, **fp), key(2.0)], 2.05, 0)
    # 14
    emote('Laugh', 'Ha! Ha! Ha!', [key(0.0, lean=-12, look=(-22, 0, 0), ra=(88, -6, 2), la=(44, 52, 8), ll=(6, 0, 5)), key(0.15, lean=-6, look=(-12, 0, 0), ra=(84, -6, 2), la=(48, 52, 8), up=0.6, ll=(6, 0, 5)), key(0.30, lean=-12, look=(-22, 0, 4), ra=(88, -6, 2), la=(44, 52, 8), ll=(6, 0, 5)),
          key(0.45, lean=-6, look=(-12, 0, 4), ra=(84, -6, 2), la=(48, 52, 8), up=0.6, ll=(6, 0, 5))], 0.6, fx='Ha')
    # 15
    sal = dict(ra=(138, 20, 32), la=(0, 0, 2), look=(-4, 0, 0), lean=-3)
    emote('Salute', 'Yes, captain', [key(0.0), key(0.2, **sal), key(1.4, **sal), key(1.6, ra=(95, 0, 20), look=(0, 0, 0)), key(1.8)], 1.85, 0)
    # 16
    emote('T-pose', 'Shows who is in charge', [key(0.0, ra=(0, 0, 90), la=(0, 0, 90)), key(1.0, ra=(0, 0, 90), la=(0, 0, 90))], 2.0, lead=0.12)
    # 17
    spin = []
    for i in range(8):
        a = i * 45
        s = math.sin(math.radians(a * 2))
        spin.append(key(i * 0.16, flip=180, up=1, turn=i * 90, mid=1, ra=(150, 0, 30), la=(150, 0, 30), rl=(30 * s, 0, 46), ll=(-30 * s, 0, 46)))
    spin.append(key(1.28, flip=180, up=1, turn=720, mid=1, ra=(150, 0, 30), la=(150, 0, 30), rl=(0, 0, 46), ll=(0, 0, 46)))
    emote('Headspin', 'Round and round on the head', spin, 1.28, fx='Music', lead=0.35)
    # 18
    emote('Zombie', 'Brains...', mirrored([key(0.0, side=5, lean=10, look=(6, 0, 14), ra=(96, 4, 2), la=(84, 4, 2), rl=(14, 0, 0), ll=(-12, 0, 2), up=0.2), key(0.35, lean=14, look=(10, 4, 4), ra=(90, 4, 2), la=(90, 4, 2), up=-0.2)], 0.7), 1.4)
    # 19
    gr = [key(0.0, lean=12, side=4, up=0.3, ra=(38, 10, 6), la=(-42, 0, 10), rl=(42, 0, 2), ll=(-6, 0, 0), look=(4, 0, 0)), key(0.13, lean=10, up=1.8, ra=(8, 0, 8), la=(-8, 0, 8), rl=(16, 0, 2), ll=(0, 0, 0)),
          key(0.26, lean=12, side=4, up=0.3, ra=(38, 10, 6), la=(-42, 0, 10), rl=(46, 0, 4), ll=(-6, 0, 0), look=(4, 0, 0)), key(0.39, lean=8, up=1.4, ra=(0, 0, 8), la=(0, 0, 8), rl=(6, 0, 0), ll=(6, 0, 0))]
    gl = mirrored(gr, 0.52)
    gl = gl + [(t + 1.04, p) for t, p in gl]
    gl += [key(2.14, lean=-6, look=(-8, 0, 0), ra=(140, 30, 4), la=(140, 30, 4), rl=(4, 0, 6), ll=(0, 0, 6)), key(2.5, lean=-10, look=(-14, 0, 0), ra=(144, 26, 8), la=(144, 26, 8), rl=(4, 0, 6), ll=(0, 0, 6), up=0.4), key(2.8, lean=-4, look=(-4, 0, 0), ra=(120, 20, 8), la=(120, 20, 8), up=0.2)]
    emote('Griddy', 'Heels, heels, glasses', gl, 3.0, fx='Music')
    # 20
    hy = mirrored([key(0.0, up=0.4, twist=14, side=6, ra=(160, 10, 12), la=(30, 20, 20), rl=(30, 0, 6), ll=(-8, 0, 2), look=(-4, 0, 6)), key(0.14, up=3.0, twist=0, ra=(100, 20, 30), la=(100, 20, 30), rl=(6, 0, 10), ll=(6, 0, 10), look=(4, 0, 0))], 0.28)
    emote('Hype', 'Arms, legs, everything at once', hy, 0.56, fx='Music')
    # 21
    ht = dict(ra=(104, 40, 0), la=(104, 40, 0), look=(-6, 0, 0))
    emote('Heart', 'For somebody special', [key(0.0, side=4, **ht), key(0.5, side=-4, up=0.5, **ht)], 1.0, fx='Hearts')
    # 22
    cry = dict(ra=(124, 34, 0), la=(124, 34, 0))
    emote('Cry', 'It was a good sword', [key(0.0, lean=14, look=(28, 6, 0), **cry), key(0.18, lean=18, look=(34, -6, 0), up=0.2, **cry), key(0.36, lean=14, look=(28, 6, 0), **cry), key(0.54, lean=17, look=(33, -6, 0), up=0.2, **cry)], 0.72, fx='Tears')
    # 23
    emote('Victory', 'Number one!', [key(0.0, up=-0.4, lean=10, ra=(60, 0, 10), la=(20, 0, 16), rl=(10, 0, 4), ll=(6, 0, 4)), key(0.20, up=7, lean=-8, look=(-20, 0, 0), ra=(178, 0, -8), la=(30, 0, 30), rl=(-20, 0, 8), ll=(34, 0, 6)), key(0.42, up=-0.4, lean=10, ra=(60, 0, 10), la=(20, 0, 16), rl=(6, 0, 4), ll=(10, 0, 4)),
          key(0.62, up=7, lean=-8, look=(-20, 0, 0), ra=(178, 0, -12), la=(178, 0, -12), rl=(34, 0, 6), ll=(-20, 0, 8))], 0.84, fx='Confetti')
    # 24
    gt = dict(ll=(16, 0, 10), rl=(-4, 0, 8))
    emote('Air guitar', 'The best solo nobody heard', [key(0.0, lean=-14, twist=-16, look=(10, -14, 0), ra=(42, 40, 12), la=(72, -8, 34), **gt), key(0.13, lean=-16, twist=-16, look=(22, -14, 0), ra=(18, 46, 12), la=(74, -4, 30), up=0.4, **gt), key(0.26, lean=-14, twist=-16, look=(6, -14, 0), ra=(42, 40, 12), la=(78, 4, 24), **gt),
          key(0.39, lean=-18, twist=-16, look=(20, -14, 0), ra=(18, 46, 12), la=(70, -10, 34), up=0.4, **gt)], 0.52, fx='Music')
    # 25
    med = dict(rl=(80, 30, 24), ll=(80, 30, 24), ra=(42, 4, 20), la=(42, 4, 20))
    emote('Meditate', 'Floats a little above it all', [key(0.0, up=-3, look=(8, 0, 0), **med), key(1.5, up=0.5, look=(4, 0, 0), **med)], 3.0, fx='Aura of calm', lead=0.5)
    # 26
    pt = dict(ra=(92, 2, 0), la=(6, 0, 4), lean=4, twist=-12, ll=(12, 0, 2), rl=(-6, 0, 2), look=(0, 12, 0))
    emote('Point', 'Over there!', [key(0.0), key(0.18, **pt), key(0.42, **{**pt, 'ra': (100, 2, 0), 'lean': 8}), key(0.62, **pt), key(1.3, **pt), key(1.55)], 1.6, 0)
    # 27
    th = dict(ra=(112, 34, -6), la=(64, 60, 4))
    emote('Think', 'Hmm...', [key(0.0, look=(-10, 10, 8), **th), key(1.0, look=(-14, -8, 2), side=2, **th), key(2.0, look=(6, -10, -5), **th)], 3.0, lead=0.3)
    # 28
    ko = mirrored([key(0.0, up=-1.8, lean=-4, ra=(80, 62, 2), la=(74, 58, 6), rl=(78, 0, 4), ll=(-10, 0, 6), look=(-4, 0, 3)), key(0.16, up=2.2, lean=0, ra=(80, 62, 2), la=(74, 58, 6), rl=(20, 0, 8), ll=(20, 0, 8), look=(0, 0, 0))], 0.32)
    emote('Kick dance', 'Arms crossed, legs flying', ko, 0.64, fx='Music')
    # 29
    emote('Spin', 'Like a top', [key(i * 0.11, turn=i * 90, ra=(0, 0, 88), la=(0, 0, 88), ll=(40, 0, 10), up=0.4 * (i & 1)) for i in range(9)], 0.88, lead=0.22)
    # 30
    sw = mirrored([key(0.0, left=1.6, side=8, twist=10, ra=(50, 30, 10), la=(40, 30, 16), rl=(0, 0, 12), ll=(8, 0, 0), look=(0, 0, -6)), key(0.25, left=0, up=0.8, ra=(70, 24, 16), la=(70, 24, 16), rl=(2, 0, 2), ll=(2, 0, 2))], 0.5)
    emote('Two-step', 'Works at every party', sw, 1.0, fx='Music')
    # 31
    cart = [key(0.0, ra=(0, 0, 160), la=(0, 0, 160), rl=(0, 0, 10), ll=(0, 0, 10), mid=1)]
    for i in range(1, 9):
        cart.append(key(0.12 + i * 0.09, roll=i * 45, up=[0, 1, 2, 2, 1, 2, 2, 1, 0][i], ra=(0, 0, 165), la=(0, 0, 165), rl=(0, 0, 34), ll=(0, 0, 34), mid=1))
    cart += [key(1.15, roll=360, ra=(0, 0, 160), la=(0, 0, 160), mid=1), key(1.4, roll=360, mid=1)]
    emote('Cartwheel', 'Once around, sideways', cart, 1.45, 0)
    # 32
    emote('Chicken', 'Bawk', mirrored([key(0.0, lean=24, look=(-20, 0, 0), front=0, ra=(-10, 0, 50), la=(-10, 0, 50), rl=(22, 0, 0), ll=(-10, 0, 0)), key(0.13, lean=28, look=(-8, 0, 0), ra=(-10, 0, 16), la=(-10, 0, 16), up=0.6)], 0.26), 0.52)


def walk(name, tip, idle, go, run, air):
    """Each: (keys, length). For go and run the length is how many blocks once around takes."""
    WALKS.append(dict(name=name, tip=tip, clips=[idle, go, run, air]))


def step(leg, arm, half, bounce=0.5, out=0, **more):
    """A plain step: one leg and the other arm to the front."""
    a = dict(lean=0, side=0, aout=4, ain=0, abase=0, twist=0, up=0)
    a.update(more)
    one = key(0.0, up=a['up'], lean=a['lean'], side=a['side'], twist=a['twist'], ra=(a['abase'] - arm, a['ain'], a['aout']), la=(a['abase'] + arm, a['ain'], a['aout']), rl=(leg, 0, out), ll=(-leg, 0, out))
    mid = key(half / 2, up=a['up'] + bounce, lean=a['lean'], ra=(a['abase'], a['ain'], a['aout']), la=(a['abase'], a['ain'], a['aout']), rl=(0, 0, out), ll=(0, 0, out))
    return mirrored([one, mid], half), half * 2


def walks():
    still = lambda *k, n=3.0: (list(k), n)
    # ninja: arms straight back
    nr = lambda leg, lean, half: (mirrored([key(0.0, lean=lean, up=0.2, ra=(-72, 0, 12), la=(-72, 0, 12), rl=(leg, 0, 0), ll=(-leg, 0, 0)), key(half / 2, lean=lean + 3, up=1.2, ra=(-78, 0, 16), la=(-78, 0, 16))], half), half * 2)
    walk('Ninja', 'Runs with the arms straight back', still(key(0, lean=4, ra=(10, 0, 6), la=(-14, 0, 6), rl=(-8, 0, 5), ll=(10, 0, 5)), key(1.4, lean=6, ra=(13, 0, 7), la=(-11, 0, 7), rl=(-8, 0, 5), ll=(10, 0, 5), up=-.1)),
         nr(34, 12, 1.0), nr(58, 32, 1.5), still(key(0, lean=18, ra=(-60, 0, 34), la=(-60, 0, 34), rl=(50, 0, 0), ll=(-24, 0, 0)), key(.5, lean=20, ra=(-66, 0, 38), la=(-66, 0, 38), rl=(54, 0, 0), ll=(-28, 0, 0)), n=1.0))
    # zombie
    def zw(half, leg, lean):
        return mirrored([key(0.0, side=7, lean=lean, look=(0, 0, 0), ra=(95, 2, 2), la=(80, 2, 2), rl=(leg, 0, 2), ll=(-leg * .7, 0, 2), up=.1), key(half / 2, lean=lean + 4, ra=(88, 2, 2), la=(88, 2, 2), up=.5)], half), half * 2
    walk('Undead', 'Slow, stiff, hungry', still(key(0, side=4, lean=6, ra=(88, 2, 2), la=(80, 2, 2)), key(1.5, side=-3, lean=9, ra=(82, 2, 2), la=(88, 2, 2)), n=3.0), zw(1.1, 26, 8), zw(1.3, 40, 16), still(key(0, ra=(140, 0, 14), la=(150, 0, 14), rl=(10, 0, 6), ll=(-14, 0, 6)), key(.4, ra=(150, 0, 14), la=(140, 0, 14), rl=(-14, 0, 6), ll=(10, 0, 6)), n=.8))
    # robot: halts at each end
    def rw(half, leg):
        a = key(0.0, ra=(-40, 0, 3), la=(40, 0, 3), rl=(leg, 0, 0), ll=(-leg, 0, 0), twist=-6)
        b = key(half * .62, ra=(-40, 0, 3), la=(40, 0, 3), rl=(leg, 0, 0), ll=(-leg, 0, 0), twist=-6)
        return mirrored([a, b], half), half * 2
    walk('Machine', 'Stops after every step', still(key(0, ra=(20, 0, 3), la=(20, 0, 3)), key(1.0, ra=(20, 0, 3), la=(20, 0, 3)), key(1.1, ra=(20, 0, 3), la=(50, 0, 3), twist=5), key(1.9, ra=(20, 0, 3), la=(50, 0, 3), twist=5), n=2.0), rw(1.0, 30), rw(1.4, 48), still(key(0, ra=(90, 0, 3), la=(90, 0, 3)), key(1, ra=(90, 0, 3), la=(90, 0, 3)), n=2))
    # hero: chest out, flies when in the air
    walk('Superhero', 'Chest out, fist first', still(key(0, lean=-5, ra=(-16, 30, 34), la=(-16, 30, 34), rl=(0, 0, 8), ll=(0, 0, 8)), key(1.6, lean=-7, ra=(-16, 30, 37), la=(-16, 30, 37), rl=(0, 0, 8), ll=(0, 0, 8), up=.1)), step(32, 30, 1.1, .5, 2, lean=-5, aout=14),
         (mirrored([key(0.0, lean=16, ra=(92, 4, 0), la=(-30, 0, 12), rl=(56, 0, 0), ll=(-56, 0, 0)), key(.75, lean=18, ra=(92, 4, 0), la=(-30, 0, 12), up=1.4)], 1.5)[:2] + [key(1.5, lean=16, ra=(92, 4, 0), la=(-30, 0, 12), rl=(-56, 0, 0), ll=(56, 0, 0)), key(2.25, lean=18, ra=(92, 4, 0), la=(-30, 0, 12), up=1.4)], 3.0),
         still(key(0, flip=52, up=4, front=-10, look=(-40, 0, 0), ra=(178, 0, 2), la=(4, 0, 8), rl=(-4, 0, 2), ll=(8, 0, 2)), key(.8, flip=55, up=4.6, front=-10, look=(-40, 0, 0), ra=(176, 0, 4), la=(2, 0, 10), rl=(2, 0, 2), ll=(2, 0, 2)), n=1.6))
    # floating
    hov = dict(rl=(6, 0, 1), ll=(-10, 0, 1))
    walk('Floating', 'The feet never touch the ground', still(key(0, up=3.2, ra=(6, 0, 16), la=(6, 0, 16), **hov), key(1.5, up=5.2, ra=(0, 0, 24), la=(0, 0, 24), **hov)), ([key(0, up=4, flip=12, ra=(-20, 0, 16), la=(-20, 0, 16), **hov), key(2, up=5, flip=14, ra=(-24, 0, 22), la=(-24, 0, 22), **hov)], 4.0),
         ([key(0, up=5, flip=30, front=-4, ra=(-34, 0, 14), la=(-34, 0, 14), **hov), key(3, up=6, flip=33, front=-4, ra=(-38, 0, 20), la=(-38, 0, 20), **hov)], 6.0), still(key(0, up=2, ra=(-10, 0, 50), la=(-10, 0, 50), **hov), key(.8, up=2, ra=(-10, 0, 70), la=(-10, 0, 70), **hov), n=1.6))
    # tiptoe
    sn = dict(lean=30)
    def tw(half, leg):
        return mirrored([key(0.0, up=.4, ra=(70, 10, 10), la=(44, 10, 10), rl=(leg, 0, 0), ll=(-8, 0, 0), **sn), key(half / 2, up=1.4, ra=(58, 10, 14), la=(58, 10, 14), rl=(leg * .5, 0, 0), ll=(0, 0, 0), **sn)], half), half * 2
    walk('Sneaky', 'On tiptoes, hands up front', still(key(0, lean=26, ra=(52, 14, 8), la=(60, 14, 8), rl=(4, 0, 3), ll=(-10, 0, 3)), key(1.2, lean=28, ra=(60, 14, 8), la=(52, 14, 8), rl=(4, 0, 3), ll=(-10, 0, 3)), n=2.4), tw(.9, 46), tw(1.3, 66), still(key(0, lean=12, ra=(120, 0, 30), la=(120, 0, 30), rl=(40, 0, 6), ll=(40, 0, 6)), key(.6, lean=14, ra=(126, 0, 34), la=(126, 0, 34), rl=(44, 0, 6), ll=(44, 0, 6)), n=1.2))
    # bouncy
    walk('Bouncy', 'Springs along, big arms', still(key(0, up=0, ra=(0, 0, 10), la=(0, 0, 10)), key(.4, up=1.4, ra=(0, 0, 22), la=(0, 0, 22)), n=.8), step(48, 62, 1.0, 3.2, 0, aout=10, lean=4), step(66, 88, 1.4, 5.0, 0, aout=12, lean=10), still(key(0, ra=(0, 0, 130), la=(0, 0, 130), rl=(0, 0, 24), ll=(0, 0, 24)), key(.25, ra=(0, 0, 100), la=(0, 0, 100), rl=(0, 0, 18), ll=(0, 0, 18)), n=.5))
    # penguin
    def pw(half, s):
        return mirrored([key(0.0, roll=s, up=.2, ra=(0, 0, 34), la=(0, 0, 26), rl=(20, 0, 4), ll=(-16, 0, 4)), key(half / 2, up=.5, ra=(0, 0, 30), la=(0, 0, 30), rl=(0, 0, 4), ll=(0, 0, 4))], half), half * 2
    walk('Penguin', 'Waddles from side to side', still(key(0, ra=(0, 0, 26), la=(0, 0, 26), rl=(0, 0, 4), ll=(0, 0, 4), roll=2), key(.8, ra=(0, 0, 32), la=(0, 0, 32), rl=(0, 0, 4), ll=(0, 0, 4), roll=-2), n=1.6), pw(.7, 11), pw(.9, 17), still(key(0, ra=(0, 0, 110), la=(0, 0, 110), rl=(0, 0, 10), ll=(0, 0, 10)), key(.12, ra=(0, 0, 50), la=(0, 0, 50), rl=(0, 0, 10), ll=(0, 0, 10)), n=.24))


emotes(); walks()
