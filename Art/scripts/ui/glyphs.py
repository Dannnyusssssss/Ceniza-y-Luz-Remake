"""Contornos de letra: pide a Blender las curvas de una tipografía y las devuelve como polígonos."""

import os

import bpy
import numpy as np

STEPS = 10


class Outlines:
    """Letras de una tipografía, en unidades de altura de mayúscula y con la Y hacia abajo (línea base en 0)."""

    def __init__(self, path):
        if not os.path.isfile(path):
            raise FileNotFoundError(f"Falta la tipografía del logotipo: {os.path.basename(path)}")
        self.font = bpy.data.fonts.load(path)
        self.cap = -min(p[:, 1].min() for p in self._raw("L"))

    def _raw(self, char):
        data = bpy.data.curves.new("glyph", "FONT")
        data.body, data.font, data.size = char, self.font, 1.0
        obj = bpy.data.objects.new("glyph", data)
        bpy.context.scene.collection.objects.link(obj)
        curve = obj.to_curve(bpy.context.evaluated_depsgraph_get())
        rings = []
        for s in curve.splines:
            pts = s.bezier_points
            ring = []
            for a, b in zip(pts, list(pts[1:]) + [pts[0]]):
                p0, p1, p2, p3 = (np.array(v[:2]) for v in (a.co, a.handle_right, b.handle_left, b.co))
                line = abs(np.cross(p3 - p0, p1 - p0)) + abs(np.cross(p3 - p0, p2 - p0)) < 1e-6
                for i in range(1 if line else STEPS):
                    t = i / STEPS
                    ring.append((1 - t) ** 3 * p0 + 3 * t * (1 - t) ** 2 * p1 + 3 * t * t * (1 - t) * p2 + t ** 3 * p3)
            rings.append(np.array(ring) * (1, -1))
        obj.to_curve_clear()
        bpy.data.objects.remove(obj)
        bpy.data.curves.remove(data)
        return rings

    def get(self, char):
        return [r / self.cap for r in self._raw(char)]
