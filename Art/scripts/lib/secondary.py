"""Movimiento secundario horneado: pelo, capa, bufanda y falda siguen al cuerpo con inercia, gravedad y choques.

Cada cadena de huesos se simula como partículas (las colas de los huesos) con un muelle casi críticamente
amortiguado hacia una dirección objetivo: la dirección rígida (seguir al padre) girada hacia la de colgar (la de
la pose de referencia, que es como cuelga de pie), con el giro limitado en grados, así nunca se anula aunque el
cuerpo esté boca abajo. Después se aplican, en este orden:
- límite de velocidad relativa al objetivo (nada sale disparado);
- choques con cápsulas del cuerpo y con lo ya simulado (la capa con la falda, el pelo con la capa);
- un elipsoide delante de la cara que el pelo no puede cruzar;
- un plano por los hombros: capa, bufanda y pelo de atrás se quedan detrás (no se vuelcan hacia delante);
- un cono por cadena: ningún hueso se aparta de su dirección rígida más de lo permitido;
- el suelo.
En los ciclos se simulan varias vueltas y se corrige la deriva para que el último fotograma enlace con el primero.
En los clips que no se repiten, el último tramo se funde de forma suave (sin rebote) con el estado asentado de la
pose final. `violations` comprueba lo mismo sobre el resultado horneado (lo usa build.py para fallar).
"""

import math

from mathutils import Quaternion, Vector

SUBSTEPS = 4
END_BLEND = 0.40  # fracción final de los clips sin bucle que se funde con el estado asentado


def _damp(k, zeta=0.85):
    return 2.0 * zeta * math.sqrt(k)


def chain_specs(layout):
    """Cadenas y sus parámetros: rigidez (1/s²), amortiguación, giro hacia colgar (grados), viento, radio,
    colisionadores, cono máximo (grados), velocidad relativa máxima (m/s) y si van detrás de los hombros."""
    specs = []
    body = ("torso", "hips", "thigh_l", "thigh_r", "calf_l", "calf_r")
    for s in ("l", "r"):
        for panel in ("front", "side", "back"):
            specs.append({"bones": [f"skirt_{panel}_{s}"], "k": 520.0, "c": _damp(520.0), "hang": 20.0,
                          "wind": 0.10, "radius": 0.022, "colliders": ("thigh_l", "thigh_r", "calf_l", "calf_r"),
                          "skirt": True, "cone": 105.0, "vmax": 2.0, "behind": None})
    for s in ("l", "c", "r"):
        specs.append({"bones": [f"cape_{s}_0{k}" for k in (1, 2, 3)], "k": 170.0, "c": _damp(170.0), "hang": 30.0,
                      "wind": 0.55, "radius": 0.020, "colliders": body + ("arm_l", "arm_r", "skirt"),
                      "cone": 45.0, "vmax": 2.5, "behind": 0.035,
                      "lateral": [abs(layout[f"cape_{s}_0{k}"][1].x) + 0.040 for k in (1, 2, 3)]})
    for s in ("l", "r"):
        specs.append({"bones": [f"scarf_{s}_0{k}" for k in (1, 2, 3, 4)], "k": 150.0, "c": _damp(150.0),
                      "hang": 55.0, "wind": 0.60, "radius": 0.016, "colliders": body + ("arm_l", "arm_r"),
                      "cone": 70.0, "vmax": 3.0, "behind": 0.035,
                      "lateral": [abs(layout[f"scarf_{s}_0{k}"][1].x) + 0.050 for k in (1, 2, 3, 4)]})
    for s in ("l", "c", "r"):
        specs.append({"bones": [f"hair_back_{s}_0{k}" for k in (1, 2, 3)], "k": 280.0, "c": _damp(280.0),
                      "hang": 35.0, "wind": 0.40, "radius": 0.016,
                      "colliders": body + ("head", "arm_l", "arm_r", "cape"), "cone": 45.0, "vmax": 2.0,
                      "behind": 0.030, "face": True})
    for s in ("l", "r"):
        specs.append({"bones": [f"hair_side_{s}_0{k}" for k in (1, 2)], "k": 380.0, "c": _damp(380.0),
                      "hang": 15.0, "wind": 0.20, "radius": 0.010, "colliders": (), "cone": 25.0, "vmax": 1.2,
                      "behind": None, "face": True})
    specs.append({"bones": ["hair_top_01"], "k": 450.0, "c": _damp(450.0), "hang": 0.0, "wind": 0.10,
                  "radius": 0.0, "colliders": (), "cone": 18.0, "vmax": 1.0, "behind": None, "face": True})
    return specs


def _closest_on_segment(p, a, b):
    ab = b - a
    t = 0.0 if ab.length_squared < 1e-12 else max(0.0, min(1.0, (p - a).dot(ab) / ab.length_squared))
    return a + ab * t


def rotate_toward(a, b, max_deg):
    """Gira la dirección `a` hacia `b` como mucho `max_deg` grados (sin pasar de `b`)."""
    a = a.normalized()
    b = b.normalized()
    ang = a.angle(b, 0.0)
    if ang < 1e-6:
        return a.copy()
    lim = math.radians(max_deg)
    if ang <= lim:
        return b.copy()
    axis = a.cross(b)
    if axis.length < 1e-8:
        axis = a.orthogonal()
    return Quaternion(axis.normalized(), lim) @ a


# ---------------------------------------------------------------------------
# Volúmenes del cuerpo
# ---------------------------------------------------------------------------

# Elipsoide de la cara en el espacio de la cabeza (respecto a la cabeza del hueso `head`, en reposo).
FACE_CENTER = Vector((0.0, -0.071, 0.065))
FACE_RADII = Vector((0.066, 0.046, 0.088))


class Body:
    """Cápsulas, elipsoide de la cara y plano de los hombros en un fotograma (espacio de diseño)."""

    def __init__(self, rig, D, pos):
        def tail(n):
            return rig.tail(n, D, pos)

        c = {}
        back = D["spine_03"] @ Vector((0, 0.012, 0))
        c["torso"] = [(pos["spine_01"] + back, tail("spine_03") + back - D["spine_03"] @ Vector((0, 0, 0.06)), 0.092)]
        hip_back = D["pelvis"] @ Vector((0, 0.030, -0.01))
        c["hips"] = [(pos["thigh_l"] + hip_back, pos["thigh_r"] + hip_back, 0.098)]
        for s in ("l", "r"):
            c[f"thigh_{s}"] = [(pos[f"thigh_{s}"], pos[f"calf_{s}"], 0.074)]
            c[f"calf_{s}"] = [(pos[f"calf_{s}"], pos[f"foot_{s}"], 0.056)]
            c[f"arm_{s}"] = [(pos[f"upperarm_{s}"], pos[f"lowerarm_{s}"], 0.048),
                             (pos[f"lowerarm_{s}"], pos[f"hand_{s}"], 0.036)]
        head_c = pos["head"] + D["head"] @ Vector((0, 0.020, 0.105))
        c["head"] = [(head_c, head_c, 0.112)]
        c["skirt"] = []
        c["cape"] = []
        self.c = c
        self.head_pos = pos["head"].copy()
        self.head_q = D["head"].copy()
        self.chest_pos = pos["spine_03"].copy()
        self.back_dir = (D["spine_03"] @ Vector((0, 1, 0))).normalized()
        self.chest_q = D["spine_03"].copy()

    def add_chain(self, group, points, radius):
        for a, b in zip(points, points[1:]):
            self.c[group].append((a.copy(), b.copy(), radius))

    def push(self, p, names, radius):
        for name in names:
            for a, b, r in self.c.get(name, ()):
                q = _closest_on_segment(p, a, b)
                d = p - q
                need = r + radius
                if d.length < need:
                    if d.length < 1e-6:
                        d = self.back_dir.copy()
                    p = q + d.normalized() * need
        return p

    # Cara ------------------------------------------------------------------
    def face_local(self, p):
        return self.head_q.inverted() @ (p - self.head_pos) - FACE_CENTER

    def face_scaled(self, p, margin):
        l = self.face_local(p)
        r = FACE_RADII + Vector((margin, margin, margin))
        return math.sqrt((l.x / r.x) ** 2 + (l.y / r.y) ** 2 + (l.z / r.z) ** 2)

    def push_face(self, p, margin):
        l = self.face_local(p)
        r = FACE_RADII + Vector((margin, margin, margin))
        s = math.sqrt((l.x / r.x) ** 2 + (l.y / r.y) ** 2 + (l.z / r.z) ** 2)
        if s >= 1.0:
            return p
        if s < 1e-6:
            l = Vector((0.0, 0.0, 1.0)) * r.z
        else:
            l = l / s
        return self.head_pos + self.head_q @ (l + FACE_CENTER)

    # Hombros ---------------------------------------------------------------
    def behind(self, p):
        return (p - self.chest_pos).dot(self.back_dir)

    def clamp_lateral(self, p, limit):
        """Que no se abra hacia los lados más que `limit` (distancia lateral en el espacio del pecho)."""
        l = self.chest_q.inverted() @ (p - self.chest_pos)
        if abs(l.x) > limit:
            l.x = math.copysign(limit, l.x)
            p = self.chest_pos + self.chest_q @ l
        return p

    def push_behind(self, p, minimum):
        d = self.behind(p)
        if d < minimum:
            p = p + self.back_dir * (minimum - d)
        return p


# ---------------------------------------------------------------------------
# Simulación
# ---------------------------------------------------------------------------

def _goal_dir(spec, rigid, hang_dir, speed):
    g = rotate_toward(rigid, hang_dir, spec["hang"])
    g = g + Vector((0, 1, 0.15)) * (spec["wind"] * speed * 0.10)
    return rotate_toward(rigid, g, spec["cone"] * 0.8)


def _step_chain(rig, spec, st, D, pos, Dp, pp, body, speed, dt):
    bones = spec["bones"]
    parent = rig.parent[bones[0]]
    for sub in range(SUBSTEPS):
        a = (sub + 1) / SUBSTEPS
        head0 = rig.fk_pos(bones[0], Dp, pp)
        head1 = rig.fk_pos(bones[0], D, pos)
        head = head0.lerp(head1, a)
        qpar = Dp[parent].slerp(D[parent], a)
        swing = Quaternion()
        for k, b in enumerate(bones):
            body_rigid = (qpar @ st["rest"][k]).normalized()
            rigid = (swing @ body_rigid).normalized()
            goal_dir = _goal_dir(spec, rigid, st["rest"][k], speed)
            L = rig.len[b]
            goal = head + goal_dir * L
            x, v = st["x"][k], st["v"][k]
            gprev = st["g"][k] if st["g"][k] is not None else goal
            vgoal = (goal - gprev) / dt
            st["g"][k] = goal
            acc = (goal - x) * spec["k"] - (v - vgoal) * spec["c"]
            v = v + acc * dt
            # Límite de velocidad relativa al objetivo.
            rel = v - vgoal
            if rel.length > spec["vmax"]:
                v = vgoal + rel.normalized() * spec["vmax"]
            x_new = x + v * dt
            x_new = head + (x_new - head).normalized() * L
            x_new = constrain(spec, x_new, head, body_rigid, L, body, k)
            st["v"][k] = (x_new - x) / dt
            st["x"][k] = x_new
            actual = (x_new - head).normalized()
            swing = rigid.rotation_difference(actual) @ swing
            head = x_new


def constrain(spec, x, head, body_rigid, L, body, k):
    """Choques, cara, hombros, cono y suelo para una partícula (dos pasadas; se reproyecta la longitud)."""
    x = _floor(spec, x, head, L)
    for _pass in range(2):
        x = _constrain_once(spec, x, head, body_rigid, L, body, k)
    if spec["bones"][0].startswith("hair"):
        x = _floor(spec, x, head, L)
    return x


def _constrain_once(spec, x, head, body_rigid, L, body, k=0):
    if spec["colliders"]:
        cols = spec["colliders"]
        # El hueso entero fuera del cuerpo (mitad y punta), no solo la punta.
        mid = head.lerp(x, 0.55)
        mid2 = body.push(mid, cols, spec["radius"] + 0.005)
        x = x + (mid2 - mid) / 0.55
        x = body.push(x, cols, spec["radius"])
        x = head + (x - head).normalized() * L
    if spec.get("face"):
        for t in (0.5, 1.0):
            q = head.lerp(x, t)
            q2 = body.push_face(q, spec["radius"] + 0.020)
            if (q2 - q).length > 0:
                x = x + (q2 - q) / t
        x = head + (x - head).normalized() * L
    if spec.get("behind") is not None:
        x = body.push_behind(x, spec["behind"])
        x = head + (x - head).normalized() * L
    if spec.get("lateral"):
        x = body.clamp_lateral(x, spec["lateral"][k])
        x = head + (x - head).normalized() * L
    d = rotate_toward(body_rigid, (x - head), spec["cone"])
    x = head + d * L
    return x


def _floor(spec, x, head, L):
    # Suelo (el mechón y la capa son más anchos que su hueso). Se aplica antes que el cuerpo: si chocan, gana el cuerpo.
    floor = spec["radius"] + (0.105 if spec["bones"][0].startswith("hair_back") else
                              0.040 if spec["bones"][0].startswith("hair") else
                              0.040 if spec["bones"][0].startswith(("cape", "scarf")) else 0.006)
    if x.z < floor:
        x.z = floor
        x = head + (x - head).normalized() * L
    return x


def _init_state(rig, spec, D, pos):
    bones = spec["bones"]
    parent = rig.parent[bones[0]]
    pts = []
    head = rig.fk_pos(bones[0], D, pos)
    for b in bones:
        pts.append(head + D[parent] @ (rig.T[b] - rig.H[b]))
        head = pts[-1]
    rest = [(rig.T[b] - rig.H[b]).normalized() for b in bones]
    return {"x": pts, "v": [Vector() for _ in bones], "g": [None for _ in bones], "rest": rest}


def _run(rig, specs, states, frames_D, frames_pos, order, speed):
    """Avanza la simulación por la secuencia `order` de fotogramas. Devuelve [(fotograma, {spec: puntos})]."""
    dt = 1.0 / 30.0 / SUBSTEPS
    wind = speed if isinstance(speed, (list, tuple)) else [speed] * len(frames_D)
    out = []
    prev = None
    for fi in order:
        D, pos = frames_D[fi], frames_pos[fi]
        Dp, pp = (frames_D[prev], frames_pos[prev]) if prev is not None else (D, pos)
        prev = fi
        body = Body(rig, D, pos)
        res = {}
        for spec in specs:
            st = states[id(spec)]
            _step_chain(rig, spec, st, D, pos, Dp, pp, body, wind[fi], dt)
            heads = [rig.fk_pos(spec["bones"][0], D, pos)] + st["x"]
            if spec["bones"][0].startswith("skirt"):
                body.add_chain("skirt", heads, 0.030)
            elif spec["bones"][0].startswith("cape"):
                body.add_chain("cape", heads, 0.018)
            res[id(spec)] = [p.copy() for p in st["x"]]
        out.append((fi, res))
    return out


def simulate(rig, frames_D, frames_pos, speed=0.0, loop=False, preroll=30):
    """Simula todas las cadenas sobre poses ya resueltas (listas de D y pos por fotograma); modifica `frames_D`.
    `speed`: la del viento en m/s, una para todo el clip o una lista con la de cada fotograma."""
    specs = [s for s in chain_specs(rig.L) if all(b in rig.H for b in s["bones"])]
    n = len(frames_D)
    states = {id(s): _init_state(rig, s, frames_D[0], frames_pos[0]) for s in specs}
    record = {}
    if loop:
        seq = _run(rig, specs, states, frames_D, frames_pos, list(range(n)) * 3 + [0], speed)
        for step, (fi, res) in enumerate(seq):
            if step >= 2 * n:
                record[step - 2 * n] = res
        for spec in specs:
            first, last = record[0][id(spec)], record[n][id(spec)]
            for i in range(n):
                t = i / n
                record[i][id(spec)] = [p - (q - f) * t for p, f, q in zip(record[i][id(spec)], first, last)]
    else:
        seq = _run(rig, specs, states, frames_D, frames_pos, [0] * preroll + list(range(n)), speed)
        for step, (fi, res) in enumerate(seq):
            if step >= preroll:
                record[step - preroll] = res
        # Estado asentado de la pose final: se sigue simulando con ella quieta y se funde al final, sin rebote.
        settle = {id(s): _init_state(rig, s, frames_D[-1], frames_pos[-1]) for s in specs}
        final = _run(rig, specs, settle, frames_D, frames_pos, [n - 1] * (preroll * 2), speed)[-1][1]
        start = int(n * (1.0 - END_BLEND))
        for i in range(start, n):
            w = (i - start) / max(1, (n - 1 - start))
            w = w * w * (3 - 2 * w)
            for spec in specs:
                record[i][id(spec)] = [p.lerp(f, w) for p, f in zip(record[i][id(spec)], final[id(spec)])]
    # Convierte a giros en mundo (y vuelve a aplicar los límites tras la corrección o la fusión).
    for fi in range(n):
        D, pos = frames_D[fi], frames_pos[fi]
        body = Body(rig, D, pos)
        for spec in specs:
            bones = spec["bones"]
            parent = rig.parent[bones[0]]
            pts = record[fi][id(spec)]
            head = rig.fk_pos(bones[0], D, pos)
            qprev = D[parent]
            heads = [head.copy()]
            for k, b in enumerate(bones):
                L = rig.len[b]
                body_rigid = (D[parent] @ (rig.T[b] - rig.H[b])).normalized()
                x = head + (pts[k] - head).normalized() * L if (pts[k] - head).length > 1e-6 else head + body_rigid * L
                x = constrain(spec, x, head, body_rigid, L, body, k)
                rigid = (qprev @ (rig.T[b] - rig.H[b])).normalized()
                q = rigid.rotation_difference((x - head).normalized()) @ qprev
                D[b] = q
                pos[b] = head
                head = head + q @ (rig.T[b] - rig.H[b])
                heads.append(head.copy())
                qprev = q
            if bones[0].startswith("skirt"):
                body.add_chain("skirt", heads, 0.030)
            elif bones[0].startswith("cape"):
                body.add_chain("cape", heads, 0.018)
    return frames_D


# ---------------------------------------------------------------------------
# Comprobación del resultado horneado
# ---------------------------------------------------------------------------

def violations(rig, D, pos):
    """Problemas de un fotograma: pelo dentro del volumen de la cara, capa o bufanda por delante de los hombros o
    dentro del pecho, capa o falda dentro de los muslos. Devuelve {tipo: peor valor}."""
    body = Body(rig, D, pos)
    worst = {}

    def note(kind, value):
        key = f"{kind} ({cur[0]})"
        worst[key] = max(worst.get(key, 0.0), value)

    cur = [""]

    for name in rig.H:
        if not name.startswith(("hair_", "cape_", "scarf_", "skirt_")):
            continue
        a = pos.get(name, rig.fk_pos(name, D, pos))
        b = a + rig.world_of(name, D) @ (rig.T[name] - rig.H[name])
        samples = [a.lerp(b, t) for t in (0.5, 1.0)]
        cur[0] = name
        for p in samples:
            if name.startswith("hair_"):
                s = body.face_scaled(p, 0.012)
                if s < 1.0:
                    note("pelo_en_la_cara_cm", (1.0 - s) * 100 * FACE_RADII.y)
            if name.startswith(("cape_", "scarf_")):
                d = body.behind(p)
                if d < 0.015:
                    note("capa_o_bufanda_delante_cm", (0.015 - d) * 100)
                for ca, cb, r in body.c["torso"]:
                    pen = r - 0.02 - (p - _closest_on_segment(p, ca, cb)).length
                    if pen > 0:
                        note("capa_o_bufanda_en_el_pecho_cm", pen * 100)
            if name.startswith(("cape_", "skirt_")):
                for leg in ("thigh_l", "thigh_r"):
                    for ca, cb, r in body.c[leg]:
                        pen = r - 0.02 - (p - _closest_on_segment(p, ca, cb)).length
                        if pen > 0:
                            note("capa_o_falda_en_el_muslo_cm", pen * 100)
    return worst
