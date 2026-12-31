"""Physics conversion checks without Unreal or network access."""
from itertools import product
from pathlib import Path
import math
import runpy
import unittest


G = runpy.run_path(str(Path(__file__).resolve().parents[1] / "SimReadyBrowser/Resources/game_assets.py"))
Bad = G["NotSupported"]
mass = G["mass_properties"]
surface = G["surface_properties"]
proxy = G["proxy"]


class Units(unittest.TestCase):
    def setUp(self):
        self.body = dict(mass=3, center=[0.1, -0.3, 0], inertia=[2, 3, 4], aligned=True)

    def test_units_parent_mass_and_handedness(self):
        out = mass(self.body, dict(self.body, mass=6), 1, 0.001)
        self.assertEqual(out, dict(mass_kg=0.003, center_cm=[10, 30, 0],
                                   inertia_kg_cm2=[20, 30, 40], mass_source="body"))

    def test_single_collider_fallback(self):
        for parent in ({}, {"mass": 0}):
            out = mass(parent, self.body, 0.01, 1)
            self.assertEqual(out["mass_source"], "collider")
            self.assertEqual(out["mass_kg"], 3)
            self.assertEqual(out["inertia_kg_cm2"], [2, 3, 4])

    def test_incomplete_or_invalid_frames_rejected(self):
        for change in (dict(inertia=[1, 1, 3]), dict(inertia=[0, 0, 0]), dict(mass=-1),
                       dict(center=[0, 0, math.inf]), dict(mass=math.nan), dict(aligned=False),
                       dict(center=None), dict(inertia=None), dict(mass=0)):
            with self.subTest(change=change), self.assertRaises(Bad):
                mass(dict(self.body, **change), {}, 1, 1)
        with self.assertRaises(Bad):
            mass({"mass": 1}, self.body, 1, 1)
        for m, kg in ((0, 1), (math.nan, 1), (1, -1)):
            with self.assertRaises(Bad):
                mass(self.body, {}, m, kg)

    def test_density_to_grams_per_cubic_centimeter(self):
        a = surface(0.5, 0.7, 0.4, 689, 1, 1)
        b = surface(0.5, 0.7, 0.4, 0.689, 0.01, 0.001)
        self.assertAlmostEqual(a["density_g_cm3"], 0.689)
        self.assertAlmostEqual(b["density_g_cm3"], a["density_g_cm3"])
        self.assertEqual(a["friction"], 0.5)
        self.assertEqual(a["static_friction"], 0.7)
        for i, bad in enumerate((-1, math.nan, 1.001, 0, -1, math.inf)):
            args = [0.5, 0.7, 0.4, 689, 1, 1]
            args[i] = bad
            with self.subTest(i=i), self.assertRaises(Bad):
                surface(*args)


def ring():
    points, indices, n = [], [], 48
    for i in range(n):
        a = (i+0.5)*math.tau/n
        for r, z in ((5,-2), (5,2), (3,2), (3,-2)):
            points.append((r*math.cos(a), r*math.sin(a), z))
        j = (i+1) % n
        for k in range(4):
            w = (k+1) % 4
            indices.extend([4*i+k, 4*j+k, 4*j+w, 4*i+w])
    return points, [4] * (4*n), indices


class Shapes(unittest.TestCase):
    def test_box(self):
        points = list(product((-5,5), (-4,4), (-3,3)))
        ids = [0,1,3,2,4,6,7,5,0,4,5,1,2,3,7,6,0,2,6,4,1,5,7,3]
        p = proxy(points, [4]*6, ids, (0,0,0), (10,8,6))
        self.assertEqual(p, dict(kind="box", shapes=1, inner_radius_cm=0))

    def test_open_box_is_not_a_solid_proxy(self):
        points = list(product((-5,5), (-4,4), (-3,3)))
        ids = [0,1,3,2,4,6,7,5,0,4,5,1,2,3,7,6,0,2,6,4]
        with self.assertRaises(Bad):
            proxy(points, [4]*5, ids, (0,0,0), (10,8,6))

    def test_open_annulus(self):
        p = proxy(*ring(), (0,0,0), (10,10,4))
        self.assertEqual(p["kind"], "annulus_z")
        self.assertAlmostEqual(p["inner_radius_cm"], 3)
        self.assertEqual(p["shapes"], 24)

    def test_closed_bore_and_bad_geometry_rejected(self):
        pts, counts, ix = ring()
        for c, indices, size in ((counts+[48], ix+list(range(2,192,4)), (10,10,4)),
                                 (counts, ix, (11,10,4)), (counts, ix[:-1], (10,10,4)),
                                 (counts, ix[:-1]+[-1], (10,10,4)),
                                 (counts, ix, (0,10,4))):
            with self.subTest(size=size), self.assertRaises(Bad):
                proxy(pts, c, indices, (0,0,0), size)


if __name__ == "__main__":
    unittest.main()
