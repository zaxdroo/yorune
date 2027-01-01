"""More emotes and ways to move: the second round. The words of a pose are explained in locker_moves_26_71.py."""
import math
import locker_moves_26_71 as first
from locker_moves_26_71 import key, other, emote, mirrored, walk, step, BEST, LOOP

BEST.update({'Frontflip': 30, 'Bow': 40, 'Shrug': 40, 'Yawn': 45, 'Sneeze': 62, 'Karate': 22, 'Splits': 50, 'Disco': 0, 'Pony ride': 0, 'Boxing': 14, 'Rage': 0, 'Handstand': 0, 'Windmill': 10, 'Look around': 15, 'Superman': 30, 'Moonwalk': 0, 'Pirouette': 12, 'Sit-ups': 50, 'DJ': 0, 'No': 25, 'Yes': 50, 'Hula': 0, 'Conductor': 0, 'Ground pound': 52})


def emotes():
    pony = mirrored([key(0.0, up=-0.6, lean=10, ra=(74, 34, 2), la=(70, 30, 2), rl=(20, 0, 16), ll=(-6, 0, 16), look=(4, 0, 4)), key(0.12, up=2.6, lean=6, ra=(92, 34, 2), la=(88, 30, 2), rl=(8, 0, 14), ll=(8, 0, 14)),
                     key(0.24, up=-0.4, lean=10, ra=(74, 34, 2), la=(70, 30, 2), rl=(24, 0, 16), ll=(-10, 0, 16), look=(4, 0, 4)), key(0.36, up=2.0, lean=6, ra=(90, 34, 2), la=(86, 30, 2), rl=(6, 0, 14), ll=(6, 0, 14))], 0.48)
    emote('Pony ride', 'Giddy up', pony, 0.96, fx='Music')
    mw = mirrored([key(0.0, lean=-5, rl=(30, 0, 1), ll=(-24, 0, 1), ra=(-28, 0, 7), la=(28, 0, 7), look=(6, 0, 0), front=1.5), key(0.38, lean=-3, up=-.2, rl=(2, 0, 1), ll=(4, 0, 1), ra=(0, 0, 7), la=(0, 0, 7), look=(2, 0, 0), front=-1.5)], 0.5)
    emote('Moonwalk', 'Forwards is backwards', mw, 1.0, fx='Music')
    wind = []
    for i in range(8):
        a = math.radians(i * 45)
        wind.append(key(i * 0.14, flip=-80, up=-8, turn=i * 45, mid=1, ra=(40, 0, 60), la=(40, 0, 60), rl=(46 + 20 * math.sin(a), 0, 40), ll=(46 - 20 * math.sin(a), 0, 40), look=(20, 0, 0)))
    emote('Windmill', 'Legs out, and around', wind + [key(1.12, flip=-80, up=-8, turn=360, mid=1, ra=(40, 0, 60), la=(40, 0, 60), rl=(46, 0, 40), ll=(46, 0, 40), look=(20, 0, 0))], 1.12, fx='Music', lead=0.35)
    emote('Frontflip', 'The other way around', [key(0.0), key(0.22, up=-0.4, lean=22, ra=(-60, 0, 12), la=(-60, 0, 12), rl=(12, 0, 0), ll=(12, 0, 0), mid=1), key(0.36, up=9, flip=40, lean=14, ra=(165, 0, -8), la=(165, 0, -8), mid=1),
          key(0.50, up=19, flip=140, lean=26, ra=(70, 0, 8), la=(70, 0, 8), rl=(84, 0, 4), ll=(84, 0, 4), mid=1), key(0.64, up=20, flip=235, lean=26, ra=(70, 0, 8), la=(70, 0, 8), rl=(84, 0, 4), ll=(84, 0, 4), mid=1),
          key(0.80, up=6, flip=335, ra=(40, 0, 40), la=(40, 0, 40), rl=(-10, 0, 4), ll=(-10, 0, 4), mid=1), key(0.90, up=-0.3, flip=360, lean=14, ra=(50, 0, 50), la=(50, 0, 50), rl=(8, 0, 8), ll=(8, 0, 8), mid=1), key(1.2, flip=360, mid=1, ra=(0, 0, 150), la=(0, 0, 150)), key(1.6, flip=360, mid=1, ra=(0, 0, 150), la=(0, 0, 150)), key(1.9, flip=360, mid=1)], 1.95, 0)
    hs = dict(mid=1, ra=(176, 0, -4), la=(176, 0, -4), look=(-36, 0, 0), up=-4.5 + 6.5)
    emote('Handstand', 'The world upside down', [key(0.0, flip=180, rl=(8, 0, 4), ll=(-10, 0, 4), side=2, **hs), key(0.7, flip=183, rl=(-8, 0, 7), ll=(6, 0, 7), side=-2, **hs), key(1.4, flip=178, rl=(4, 0, 3), ll=(-4, 0, 3), side=1, **hs)], 2.1, lead=0.4)
    emote('Splits', 'Do not try this at home', [key(0.0), key(0.3, up=3, ra=(0, 0, 60), la=(0, 0, 60), rl=(0, 0, 20), ll=(0, 0, 20)), key(0.55, up=-10.4, rl=(0, 0, 86), ll=(0, 0, 86), ra=(0, 0, 100), la=(0, 0, 100)), key(0.8, up=-10.2, rl=(0, 0, 86), ll=(0, 0, 86), ra=(0, 0, 150), la=(0, 0, 150), look=(-8, 0, 0)),
          key(1.9, up=-10.2, rl=(0, 0, 86), ll=(0, 0, 86), ra=(0, 0, 156), la=(0, 0, 156), look=(-8, 0, 0)), key(2.3, up=1, rl=(0, 0, 12), ll=(0, 0, 12), ra=(0, 0, 30), la=(0, 0, 30)), key(2.55)], 2.6, 0, fx='Confetti')
    lie = dict(flip=-90, up=2.2, front=13, rl=(26, 0, 4), ll=(26, 0, 4))
    emote('Sit-ups', 'Only ninety-nine to go', [key(0.0, ra=(150, 50, 0), la=(150, 50, 0), lean=4, **lie), key(0.45, ra=(140, 50, 0), la=(140, 50, 0), lean=62, look=(10, 0, 0), **lie), key(0.62, ra=(140, 50, 0), la=(140, 50, 0), lean=64, look=(12, 0, 0), **lie)], 1.1, lead=0.4)
    bow = dict(ra=(40, 66, 4), la=(-34, 0, 20), lean=52, look=(22, 0, 0), ll=(10, 0, 4), rl=(-8, 0, 2))
    emote('Bow', 'Thank you, thank you', [key(0.0), key(0.45, **bow), key(1.1, **{**bow, 'lean': 55}), key(1.55, lean=-3), key(1.75)], 1.8, 0)
    shrug = dict(ra=(34, -46, 34), la=(34, -46, 34), look=(-4, 0, 14), up=0.2)
    emote('Shrug', 'No idea', [key(0.0), key(0.25, **shrug), key(0.9, **{**shrug, 'look': (-2, 0, -12)}), key(1.3, **shrug), key(1.6)], 1.65, 0, fx='Question')
    emote('Yes', 'Nods', [key(0.0, look=(-10, 0, 0), ra=(0, 0, 4), la=(0, 0, 4)), key(0.22, look=(26, 0, 0), lean=3, ra=(0, 0, 4), la=(0, 0, 4))], 0.45)
    emote('No', 'Shakes the head', [key(0.0, look=(4, 0, 0), ra=(0, 0, 4), la=(0, 0, 4)), key(0.15, look=(4, 38, 0), ra=(0, 0, 4), la=(0, 0, 4)), key(0.30, look=(4, 0, 0), ra=(0, 0, 4), la=(0, 0, 4)), key(0.45, look=(4, -38, 0), ra=(0, 0, 4), la=(0, 0, 4))], 0.6)
    yw = dict(ra=(0, 0, 158), la=(122, 40, 0), look=(-30, 0, 8), lean=-14, side=-5)
    emote('Yawn', 'What time is it?', [key(0.0), key(0.5, **yw), key(1.4, **{**yw, 'look': (-34, 0, 4), 'lean': -17}), key(1.9, lean=8, look=(18, 0, 0)), key(2.3)], 2.35, 0, fx='Zzz')
    emote('Swim', 'Nobody told them there is no water', [key(0.0, flip=78, up=6, front=-12, look=(-46, 0, 0), ra=(176, 0, 2), la=(0, 0, 8), rl=(14, 0, 2), ll=(-14, 0, 2), roll=0), key(0.3, flip=80, up=7, front=-12, look=(-46, 0, 0), ra=(90, 0, 6), la=(-60, 0, 30), rl=(-12, 0, 2), ll=(12, 0, 2)),
          key(0.6, flip=78, up=6, front=-12, look=(-46, 0, 0), ra=(0, 0, 8), la=(176, 0, 2), rl=(14, 0, 2), ll=(-14, 0, 2)), key(0.9, flip=80, up=7, front=-12, look=(-46, 0, 0), ra=(-60, 0, 30), la=(90, 0, 6), rl=(-12, 0, 2), ll=(12, 0, 2))], 1.2, fx='Bubbles', lead=0.35)
    sm = dict(flip=74, front=-12, look=(-52, 0, 0), ra=(178, 0, 0), la=(6, 0, 8), rl=(-4, 0, 2), ll=(6, 0, 2))
    emote('Superman', 'Up, up and away', [key(0.0, up=10, **sm), key(0.6, up=14, roll=10, **sm), key(1.2, up=11, **sm), key(1.8, up=14, roll=-10, **sm)], 2.4, fx='Sparkles', lead=0.4)
    guard = dict(ra=(104, 30, 6), la=(104, 30, 6), ll=(12, 0, 4), rl=(-10, 0, 4))
    emote('Boxing', 'Left, right, uppercut', [key(0.0, lean=8, up=.3, **guard), key(0.10, lean=12, twist=-22, ra=(104, 30, 6), la=(92, -4, 0), ll=(14, 0, 4), rl=(-10, 0, 4)), key(0.22, lean=8, up=.6, **guard), key(0.32, lean=12, twist=24, ra=(92, -4, 0), la=(104, 30, 6), ll=(12, 0, 4), rl=(-12, 0, 4)),
          key(0.46, lean=8, **guard), key(0.58, lean=16, side=6, up=-.4, ra=(40, 10, 6), la=(104, 30, 6), ll=(12, 0, 4), rl=(-10, 0, 4)), key(0.70, lean=-6, up=1.6, ra=(160, 10, 0), la=(104, 30, 6), ll=(8, 0, 4), rl=(-12, 0, 4)), key(0.90, lean=8, up=.3, **guard)], 1.05)
    emote('Karate', 'A kick for the door', [key(0.0), key(0.22, lean=6, ra=(90, 30, 20), la=(90, 30, 20), ll=(10, 0, 6), rl=(-10, 0, 6)), key(0.42, lean=-26, side=6, twist=-14, ra=(60, 10, 40), la=(100, 30, 10), rl=(98, 0, 6), ll=(-4, 0, 2)), key(0.62, lean=-26, side=6, twist=-14, ra=(60, 10, 40), la=(100, 30, 10), rl=(98, 0, 6), ll=(-4, 0, 2)),
          key(0.85, lean=10, ra=(90, 30, 20), la=(90, 30, 20), rl=(16, 0, 6), ll=(-12, 0, 6)), key(1.0, lean=12, twist=26, ra=(92, 0, 0), la=(40, 0, 30), rl=(16, 0, 6), ll=(-14, 0, 6)), key(1.4, lean=12, twist=26, ra=(92, 0, 0), la=(40, 0, 30), rl=(16, 0, 6), ll=(-14, 0, 6)), key(1.7)], 1.75, 0)
    emote('Air drums', 'The neighbours love it', [key(0.0, lean=12, look=(14, 0, 4), ra=(96, 12, 6), la=(52, 12, 8), rl=(16, 0, 8), ll=(2, 0, 8)), key(0.11, lean=9, look=(4, 0, 0), ra=(50, 12, 8), la=(96, 12, 6), rl=(4, 0, 8), ll=(2, 0, 8)), key(0.22, lean=12, look=(14, 0, -4), ra=(98, -14, 10), la=(52, 12, 8), rl=(16, 0, 8), ll=(2, 0, 8)),
          key(0.33, lean=9, look=(4, 0, 0), ra=(50, 12, 8), la=(98, -14, 10), rl=(4, 0, 8), ll=(2, 0, 8)), key(0.44, lean=-6, look=(-14, 0, 0), ra=(150, 0, -10), la=(150, 0, -10), rl=(2, 0, 8), ll=(2, 0, 8)), key(0.55, lean=18, look=(20, 0, 0), ra=(56, -10, 10), la=(56, -10, 10), rl=(16, 0, 8), ll=(2, 0, 8))], 0.66, fx='Music')
    dj = dict(la=(128, 20, 4), rl=(0, 0, 5), ll=(8, 0, 5))
    emote('DJ', 'One hand on the headphones', [key(0.0, up=0, lean=12, look=(16, -10, 6), ra=(60, 20, 4), **dj), key(0.15, up=.8, lean=10, look=(4, -10, 4), ra=(62, -4, 4), **dj), key(0.30, up=0, lean=12, look=(16, -10, 6), ra=(60, 30, 4), **dj), key(0.45, up=.8, lean=10, look=(4, -10, 4), ra=(62, 4, 4), **dj)], 0.6, fx='Music')
    emote('Disco', 'Up to the ceiling, down to the floor', [key(0.0, side=-9, twist=-12, left=.6, ra=(0, 0, 152), la=(-6, 34, 26), rl=(0, 0, 12), ll=(8, 0, 4), look=(-16, 14, 0)), key(0.34, side=6, twist=14, left=-.6, ra=(46, 62, 4), la=(-6, 34, 26), rl=(0, 0, 8), ll=(12, 0, 10), look=(18, -14, 0))], 0.68, fx='Music')
    emote('Twist', 'Like it is 1962', mirrored([key(0.0, twist=-20, turn=24, up=-.4, lean=5, ra=(70, 10, 12), la=(44, 20, 12), rl=(10, 0, 5), ll=(6, 0, 5), look=(0, -6, 4)), key(0.15, up=.3, lean=3, ra=(58, 14, 12), la=(58, 14, 12), rl=(4, 0, 5), ll=(4, 0, 5))], 0.3), 0.6, fx='Music')
    emote('Pirouette', 'Ballet, in boots', [key(i * 0.12, turn=i * 90, up=1.5 + .3 * (i & 1), ra=(166, 0, 14), la=(166, 0, 14), ll=(40, 62, 20), rl=(0, 0, 0), look=(-6, 0, 0)) for i in range(9)], 0.96, fx='Sparkles', lead=0.25)
    emote('Rage', 'Calm down', mirrored([key(0.0, lean=12, side=4, look=(8, 10, 0), ra=(-20, 0, 24), la=(-20, 0, 24), rl=(44, 0, 4), ll=(0, 0, 4), up=.8), key(0.14, lean=18, look=(14, 0, 0), ra=(-26, 0, 20), la=(-26, 0, 20), rl=(0, 0, 4), ll=(0, 0, 4), up=-.3)], 0.26), 0.52, fx='Angry')
    emote('Look around', 'Did you hear that?', [key(0.0, look=(0, 0, 0), lean=6, ra=(146, 24, 20), la=(0, 0, 4)), key(0.5, look=(-2, 52, 0), twist=22, lean=8, ra=(146, 24, 20), la=(0, 0, 4)), key(1.3, look=(-2, 56, 0), twist=24, lean=8, ra=(146, 24, 20), la=(0, 0, 4)), key(1.9, look=(-2, -52, 0), twist=-22, lean=8, ra=(146, 24, 20), la=(0, 0, 4)), key(2.7, look=(-2, -56, 0), twist=-24, lean=8, ra=(146, 24, 20), la=(0, 0, 4))], 3.3, fx='Question')
    emote('Sneeze', 'Bless you', [key(0.0), key(0.4, lean=-8, look=(-20, 0, 0), ra=(100, 40, 6), la=(0, 0, 8)), key(0.9, lean=-16, look=(-34, 0, 0), ra=(112, 44, 6), la=(0, 0, 12)), key(1.04, lean=36, look=(34, 0, 0), ra=(126, 44, 0), la=(-40, 0, 20), up=1), key(1.3, lean=30, look=(28, 0, 0), ra=(122, 44, 0), la=(-30, 0, 16)), key(1.7)], 1.75, 0, fx='Tears')
    emote('Hula', 'The hips do not lie', [key(i * 0.2, left=1.6 * math.cos(i * math.pi / 2), front=1.4 * math.sin(i * math.pi / 2), side=-9 * math.cos(i * math.pi / 2), lean=-9 * math.sin(i * math.pi / 2), look=(6 * math.sin(i * math.pi / 2), 0, 8 * math.cos(i * math.pi / 2)), ra=(0, 0, 72 + 10 * (i & 1)), la=(0, 0, 72 + 10 * (i & 1)), rl=(2, 0, 7), ll=(2, 0, 7)) for i in range(4)], 0.8, fx='Cherry petals')
    emote('Conductor', 'An orchestra of sheep', mirrored([key(0.0, ra=(130, -10, 20), la=(70, 20, 6), look=(-4, 12, 0), twist=6), key(0.25, ra=(80, 34, 4), la=(112, -6, 16), look=(4, 0, 0)), key(0.45, up=.5, ra=(100, 0, 26), la=(84, 30, 4), look=(-8, -8, 0))], 0.6), 1.2, fx='Music')
    emote('Ground pound', 'The floor had it coming', [key(0.0), key(0.3, up=8, lean=-16, ra=(172, 0, -6), la=(172, 0, -6), rl=(-20, 0, 4), ll=(30, 0, 4)), key(0.5, up=12, lean=-20, ra=(184, 0, -6), la=(184, 0, -6), rl=(-24, 0, 4), ll=(34, 0, 4)), key(0.66, up=-5.5, lean=58, ra=(70, 10, 4), la=(70, 10, 4), rl=(62, 0, 14), ll=(-44, 0, 8), look=(-20, 0, 0)),
          key(1.2, up=-5.5, lean=54, ra=(70, 10, 4), la=(70, 10, 4), rl=(62, 0, 14), ll=(-44, 0, 8), look=(-30, 0, 0)), key(1.55)], 1.6, 0, fx='Angry')


def walks():
    still = lambda *k, n=3.0: (list(k), n)
    def cat(half, leg, arm):
        return mirrored([key(0.0, side=7, twist=-8, up=.2, ra=(-arm, 0, 8), la=(arm, 0, 8), rl=(leg, 0, -5), ll=(-leg, 0, -5)), key(half / 2, up=.9, ra=(0, 0, 8), la=(0, 0, 8))], half), half * 2
    walk('Catwalk', 'One foot before the other', still(key(0, side=4, left=.7, ra=(-4, 0, 9), la=(3, 0, 5), rl=(0, 0, 2), ll=(9, 0, 7), look=(0, 6, -3)), key(1.6, side=5, left=.7, ra=(-2, 0, 11), la=(5, 0, 6), rl=(0, 0, 2), ll=(9, 0, 7), look=(0, -5, -3))), cat(1.0, 30, 22), cat(1.4, 48, 46),
         still(key(0, ra=(0, 0, 30), la=(0, 0, 30), rl=(30, 0, 2), ll=(-20, 0, 2)), key(.5, ra=(0, 0, 38), la=(0, 0, 38), rl=(26, 0, 2), ll=(-24, 0, 2)), n=1.0))
    wing = dict(ra=(0, 0, 88), la=(0, 0, 88))
    def plane(half, leg, lean, tilt):
        return mirrored([key(0.0, roll=tilt, lean=lean, rl=(leg, 0, 0), ll=(-leg, 0, 0), **wing), key(half / 2, roll=tilt * .6, up=.9, lean=lean, **wing), key(half, lean=lean, rl=(-leg, 0, 0), ll=(leg, 0, 0), **wing), key(half * 1.5, roll=-tilt * .6, up=.9, lean=lean, **wing)], half * 2), half * 4
    walk('Airplane', 'Arms out, and brrrm', still(key(0, roll=2, **wing), key(1.5, roll=-2, **wing)), plane(1.0, 30, 8, 7), plane(1.4, 52, 18, 12), still(key(0, flip=40, up=3, front=-6, look=(-30, 0, 0), roll=8, rl=(-2, 0, 3), ll=(4, 0, 3), **wing), key(1.0, flip=42, up=4, front=-6, look=(-30, 0, 0), roll=-8, rl=(4, 0, 3), ll=(-2, 0, 3), **wing), n=2.0))
    def ape(half, leg, arm, lean):
        return mirrored([key(0.0, lean=lean, side=6, up=-1, ra=(lean + 8 - arm, 0, 16), la=(lean + 8 + arm, 0, 16), rl=(leg, 0, 12), ll=(-leg * .6, 0, 12)), key(half / 2, lean=lean + 3, up=.3, ra=(lean + 8, 0, 20), la=(lean + 8, 0, 20), rl=(0, 0, 12), ll=(0, 0, 12))], half), half * 2
    walk('Gorilla', 'The knuckles reach the floor', still(key(0, lean=34, up=-.8, ra=(40, 0, 18), la=(44, 0, 18), rl=(4, 0, 12), ll=(4, 0, 12), side=2), key(1.3, lean=36, up=-.4, ra=(44, 0, 18), la=(40, 0, 18), rl=(4, 0, 12), ll=(4, 0, 12), side=-2), n=2.6), ape(.9, 26, 28, 36), ape(1.3, 44, 52, 46),
         still(key(0, lean=10, ra=(150, 0, 0), la=(150, 0, 0), rl=(20, 0, 20), ll=(20, 0, 20)), key(.2, lean=14, ra=(120, 0, 10), la=(160, 0, 0), rl=(30, 0, 20), ll=(10, 0, 20)), n=.4))
    def march(half, leg, arm):
        return mirrored([key(0.0, up=.3, lean=-4, ra=(-20, 0, 3), la=(arm, 10, 2), rl=(leg, 0, 0), ll=(0, 0, 0)), key(half / 2, lean=-4, up=.8, ra=(20, 0, 3), la=(20, 0, 3), rl=(leg * .4, 0, 0), ll=(-10, 0, 0))], half), half * 2
    walk('Parade', 'Left, two, three, four', still(key(0, lean=-4, ra=(0, 0, 2), la=(0, 0, 2)), key(1.5, lean=-5, ra=(0, 0, 2), la=(0, 0, 2), up=.1)), march(1.0, 68, 88), march(1.3, 84, 104), still(key(0, lean=-4, ra=(138, 20, 32), la=(0, 0, 2), rl=(0, 0, 2), ll=(0, 0, 2)), key(1, lean=-4, ra=(138, 20, 32), la=(0, 0, 2), rl=(0, 0, 2), ll=(0, 0, 2)), n=2))


emotes(); walks()
EMOTES, WALKS = first.EMOTES, first.WALKS
