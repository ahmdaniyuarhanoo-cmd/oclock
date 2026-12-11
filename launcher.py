import json
import math
import random
import time
import tkinter as tk
from pathlib import Path

from graphics_panel import WatchGraphicsController
from system_panel import SystemPanel
from updater import SilentUpdater

BASE_W = 480
BASE_H = 270


class PocketWatchSectorArt:
    """يبني صورة الخلفية والميناء والإطار مرة واحدة عند التغير ويحسب هندسة العقارب والبوصلة."""

    def __init__(
        self,
        width: int = BASE_W,
        height: int = BASE_H,
        seed: int = 20261210,
        graphics_controller: WatchGraphicsController | None = None,
    ) -> None:
        self.w = width
        self.h = height
        self.rng = random.Random(seed)
        self.graphics = graphics_controller or WatchGraphicsController(initial_tab="startup", seed=seed)

        self.dial_sparkles = [
            (
                self.rng.uniform(-0.85, 0.85),
                self.rng.uniform(-0.85, 0.85),
                self.rng.choice([1, 1, 2]),
                self.rng.choice([
                    (255, 226, 138),
                    (195, 145, 255),
                    (235, 245, 255),
                ]),
            )
            for _ in range(95)
        ]

        self._bg_star_ratios = [
            (
                self.rng.random(),
                self.rng.random(),
                self.rng.choice([1, 2]),
            )
            for _ in range(75)
        ]
        self.bg_stars = self._build_bg_stars()
        self._geom = self._compute_geometry(self.w, self.h)

    def _build_bg_stars(self) -> list[tuple[int, int, int]]:
        return [
            (
                min(self.w - 1, max(0, int(rx * (self.w - 1)))),
                min(self.h - 1, max(0, int(ry * (self.h - 1)))),
                kind,
            )
            for rx, ry, kind in self._bg_star_ratios
        ]

    @classmethod
    def _compute_geometry(cls, w: int, h: int) -> dict[str, float]:
        ref_h = min(h, w * 0.5625)
        watch_r = ref_h * 0.76
        watch_cx = w * 0.14 - watch_r * 0.05
        watch_cy = h * 0.34
        dial_r = watch_r * 0.70
        sub_ang = cls._hour_to_rad(4.25)
        sub_cx = watch_cx + math.cos(sub_ang) * (dial_r * 0.56)
        sub_cy = watch_cy + math.sin(sub_ang) * (dial_r * 0.56)
        sub_r = dial_r * 0.21
        return {
            "watch_cx": watch_cx,
            "watch_cy": watch_cy,
            "dial_r": dial_r,
            "sub_cx": sub_cx,
            "sub_cy": sub_cy,
            "sub_r": sub_r,
        }

    def set_viewport_size(self, width: int, height: int) -> bool:
        w = max(16, int(width))
        h = max(16, int(height))
        if w != self.w or h != self.h:
            self.w = w
            self.h = h
            self.bg_stars = self._build_bg_stars()
            self._geom = self._compute_geometry(self.w, self.h)
            return True
        return False

    @staticmethod
    def _lerp(a: float, b: float, t: float) -> float:
        t = max(0.0, min(1.0, t))
        return a + (b - a) * t

    @classmethod
    def _lerp_rgb(
        cls,
        c0: tuple[int, int, int],
        c1: tuple[int, int, int],
        t: float,
    ) -> tuple[int, int, int]:
        return (
            int(cls._lerp(c0[0], c1[0], t)),
            int(cls._lerp(c0[1], c1[1], t)),
            int(cls._lerp(c0[2], c1[2], t)),
        )

    @classmethod
    def _boost_glow(
        cls,
        rgb: tuple[int, int, int],
        glow: float,
        highlight_target: tuple[int, int, int] = (255, 252, 240),
        amount: float = 0.72,
    ) -> tuple[int, int, int]:
        if glow <= 0.0:
            return rgb
        return cls._lerp_rgb(rgb, highlight_target, min(1.0, glow * amount))

    @staticmethod
    def _put_px(
        buf: bytearray,
        w: int,
        h: int,
        x: int,
        y: int,
        rgb: tuple[int, int, int],
        blend_add: bool = False,
    ) -> None:
        if x < 0 or x >= w or y < 0 or y >= h:
            return
        idx = (y * w + x) * 3
        if blend_add:
            buf[idx] = min(255, buf[idx] + rgb[0])
            buf[idx + 1] = min(255, buf[idx + 1] + rgb[1])
            buf[idx + 2] = min(255, buf[idx + 2] + rgb[2])
        else:
            buf[idx] = rgb[0]
            buf[idx + 1] = rgb[1]
            buf[idx + 2] = rgb[2]

    def _draw_line_px(
        self,
        buf: bytearray,
        x0: float,
        y0: float,
        x1: float,
        y1: float,
        rgb: tuple[int, int, int],
        thickness: int = 1,
    ) -> None:
        dx = x1 - x0
        dy = y1 - y0
        steps = max(1, int(max(abs(dx), abs(dy)) * 1.5))
        for s in range(steps + 1):
            t = s / steps
            px = int(round(x0 + dx * t))
            py = int(round(y0 + dy * t))
            if thickness <= 1:
                self._put_px(buf, self.w, self.h, px, py, rgb)
            else:
                half = thickness // 2
                for oy in range(-half, half + 1):
                    for ox in range(-half, half + 1):
                        self._put_px(buf, self.w, self.h, px + ox, py + oy, rgb)

    def _draw_compass_subdial_base(
        self,
        buf: bytearray,
        sub_cx: float,
        sub_cy: float,
        sub_r: float,
        dial_pal: dict[str, tuple[int, int, int]],
        glow: float,
    ) -> None:
        gold_hi = self._boost_glow((255, 232, 150), glow, (255, 255, 245), 0.65)
        bronze_dk = self._boost_glow((86, 56, 20), glow, (185, 155, 95), 0.5)

        sub_center = dial_pal["center"]
        sub_mid = dial_pal["mid"]
        sub_deep = dial_pal["deep"]
        ring_col = self._boost_glow(dial_pal["ring"], glow, (255, 255, 255), 0.6)

        bezel_r = sub_r + 2.2
        tick_ring_r = sub_r * 0.80
        inner_ring_r = sub_r * 0.54

        min_x = max(0, int(math.floor(sub_cx - bezel_r - 2)))
        max_x = min(self.w - 1, int(math.ceil(sub_cx + bezel_r + 2)))
        min_y = max(0, int(math.floor(sub_cy - bezel_r - 2)))
        max_y = min(self.h - 1, int(math.ceil(sub_cy + bezel_r + 2)))

        for y in range(min_y, max_y + 1):
            dy = y - sub_cy
            for x in range(min_x, max_x + 1):
                dx = x - sub_cx
                r = math.hypot(dx, dy)
                if r > bezel_r:
                    continue

                ang = math.atan2(dy, dx)

                if r >= sub_r:
                    rim_light = 0.5 + 0.5 * math.cos(ang - 0.65)
                    col = self._lerp_rgb(bronze_dk, gold_hi, rim_light)
                    if abs(r - bezel_r) < 0.75 or abs(r - sub_r) < 0.75:
                        col = gold_hi
                    self._put_px(buf, self.w, self.h, x, y, col)
                    continue

                rt = max(0.0, min(1.0, r / max(1.0, sub_r)))
                if rt < 0.45:
                    col = self._lerp_rgb(sub_center, sub_mid, rt / 0.45)
                else:
                    col = self._lerp_rgb(sub_mid, sub_deep, (rt - 0.45) / 0.55)

                shine = max(0.0, math.cos((dx + dy) * 0.14)) * (1.0 - rt * 0.6)
                col = self._lerp_rgb(col, ring_col, shine * 0.35)

                if abs(r - tick_ring_r) < 0.65 or abs(r - inner_ring_r) < 0.65:
                    col = self._lerp_rgb(col, ring_col, 0.78)

                self._put_px(buf, self.w, self.h, x, y, col)

        for k in range(12):
            a = k * (math.pi / 6.0)
            is_cardinal = (k % 3 == 0)
            r0 = sub_r * (0.72 if is_cardinal else 0.78)
            r1 = sub_r * 0.94
            self._draw_line_px(
                buf,
                sub_cx + math.cos(a) * r0,
                sub_cy + math.sin(a) * r0,
                sub_cx + math.cos(a) * r1,
                sub_cy + math.sin(a) * r1,
                gold_hi if is_cardinal else ring_col,
                thickness=1,
            )

        star_x = int(round(sub_cx))
        star_y = int(round(sub_cy - sub_r * 0.34))
        self._put_px(buf, self.w, self.h, star_x, star_y, (255, 255, 245), blend_add=True)
        for ox, oy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
            self._put_px(buf, self.w, self.h, star_x + ox, star_y + oy, ring_col, blend_add=True)

    def _draw_blue_star_in_crescent(
        self,
        buf: bytearray,
        sx: float,
        sy: float,
        outer_r: float,
        outward_ang: float,
        glow: float,
    ) -> None:
        """يرسم النجمة الثمانية داخل الهلال باللون الأحمر الياقوتي المتوهج."""
        inner_r = outer_r * 0.38
        points = 8
        verts: list[tuple[float, float]] = []
        for i in range(points * 2):
            ang = outward_ang + i * (math.pi / points)
            rad = outer_r if i % 2 == 0 else inner_r
            verts.append((sx + math.cos(ang) * rad, sy + math.sin(ang) * rad))

        min_x = max(0, int(math.floor(sx - outer_r - 2)))
        max_x = min(self.w - 1, int(math.ceil(sx + outer_r + 2)))
        min_y = max(0, int(math.floor(sy - outer_r - 2)))
        max_y = min(self.h - 1, int(math.ceil(sy + outer_r + 2)))

        def point_in_poly(px: float, py: float) -> bool:
            inside = False
            n = len(verts)
            j = n - 1
            for i in range(n):
                xi, yi = verts[i]
                xj, yj = verts[j]
                cond = ((yi > py) != (yj > py)) and (
                    px < (xj - xi) * (py - yi) / ((yj - yi) if abs(yj - yi) > 1e-9 else 1e-9) + xi
                )
                if cond:
                    inside = not inside
                j = i
            return inside

        ruby_center = (255, 195, 200)
        ruby_edge = (225, 38, 58)

        for y in range(min_y, max_y + 1):
            for x in range(min_x, max_x + 1):
                if not point_in_poly(x + 0.5, y + 0.5):
                    continue
                dx = (x + 0.5) - sx
                dy = (y + 0.5) - sy
                dist = math.hypot(dx, dy)
                ang = math.atan2(dy, dx)
                facet = 0.5 + 0.5 * math.cos((ang - outward_ang) * 4.0)
                t = max(0.0, min(1.0, dist / max(1.0, outer_r)))

                col = self._lerp_rgb(ruby_center, ruby_edge, min(1.0, t * (0.85 + 0.35 * (1.0 - facet))))
                if facet > 0.82 and t > 0.25:
                    col = self._lerp_rgb(col, (255, 130, 145), 0.35)

                col = self._boost_glow(col, glow, (255, 225, 230), 0.85)
                self._put_px(buf, self.w, self.h, x, y, col)

        tip_glow = self._boost_glow(ruby_edge, glow, (255, 195, 200), 0.9)
        for i in range(0, points * 2, 2):
            vx, vy = verts[i]
            self._put_px(buf, self.w, self.h, int(round(vx)), int(round(vy)), tip_glow, blend_add=True)

    def _draw_crescent_with_star(
        self,
        buf: bytearray,
        cx: float,
        cy: float,
        r_outer: float,
        outward_ang: float,
        glow: float,
    ) -> None:
        cut_offset_x = math.cos(outward_ang) * (r_outer * 0.42)
        cut_offset_y = math.sin(outward_ang) * (r_outer * 0.42)
        cut_cx = cx + cut_offset_x
        cut_cy = cy + cut_offset_y
        cut_r = r_outer * 0.84

        pad = int(math.ceil(r_outer + 3))
        min_x = max(0, int(math.floor(cx - pad)))
        max_x = min(self.w - 1, int(math.ceil(cx + pad)))
        min_y = max(0, int(math.floor(cy - pad)))
        max_y = min(self.h - 1, int(math.ceil(cy + pad)))

        for y in range(min_y, max_y + 1):
            for x in range(min_x, max_x + 1):
                px = x + 0.5
                py = y + 0.5
                d_out = math.hypot(px - cx, py - cy)
                if d_out > r_outer:
                    continue
                d_cut = math.hypot(px - cut_cx, py - cut_cy)
                if d_cut < cut_r:
                    continue

                thickness = max(0.0, 1.0 - (d_cut - cut_r) / max(1.0, r_outer * 0.45))
                ang = math.atan2(py - cy, px - cx)
                rim_glow = 0.5 + 0.5 * math.cos(ang - outward_ang)

                base_col = self._lerp_rgb((245, 200, 92), (255, 225, 165), rim_glow * 0.55)
                if d_out > r_outer - 1.15:
                    col = (255, 245, 205)
                else:
                    col = self._lerp_rgb((175, 128, 45), base_col, min(1.0, thickness * 1.15))

                col = self._boost_glow(col, glow, (255, 252, 232), 0.78)
                self._put_px(buf, self.w, self.h, x, y, col)

        star_x = cx + math.cos(outward_ang) * (r_outer * 0.52)
        star_y = cy + math.sin(outward_ang) * (r_outer * 0.52)
        self._draw_blue_star_in_crescent(
            buf=buf,
            sx=star_x,
            sy=star_y,
            outer_r=max(3.6, r_outer * 0.44),
            outward_ang=outward_ang,
            glow=glow,
        )

    @staticmethod
    def _hour_to_rad(hour_val: float) -> float:
        deg = -90.0 + hour_val * 30.0
        return math.radians(deg)

    def render_background_ppm(self, dial_pal: dict[str, tuple[int, int, int]], glow: float) -> bytes:
        w, h = self.w, self.h
        buf = bytearray(w * h * 3)

        for y in range(h):
            t = y / max(1, h - 1)
            row_col = self._lerp_rgb((6, 10, 18), (11, 18, 32), t)
            row_start = y * w * 3
            for x in range(w):
                i = row_start + x * 3
                buf[i] = row_col[0]
                buf[i + 1] = row_col[1]
                buf[i + 2] = row_col[2]

        bg_star_col = self._boost_glow((150, 180, 220), glow, (255, 255, 255), 0.95)
        bg_star_dim = self._boost_glow((85, 110, 145), glow, (220, 238, 255), 0.85)
        for sx, sy, s_kind in self.bg_stars:
            self._put_px(buf, w, h, sx, sy, bg_star_col, blend_add=True)
            if s_kind == 2:
                self._put_px(buf, w, h, sx + 1, sy, bg_star_dim, blend_add=True)

        watch_cx = self._geom["watch_cx"]
        watch_cy = self._geom["watch_cy"]
        dial_r = self._geom["dial_r"]
        watch_r = dial_r / 0.70
        bezel_inner_r = dial_r
        bezel_outer_r = watch_r * 0.96
        case_outer_r = watch_r

        gold_hi = self._boost_glow((255, 246, 200), glow, (255, 255, 250), 0.7)
        gold_bright = self._boost_glow((245, 200, 92), glow, (255, 248, 210), 0.65)
        gold_mid = self._boost_glow((212, 158, 56), glow, (255, 236, 175), 0.6)
        bronze_dk = self._boost_glow((84, 54, 18), glow, (180, 145, 85), 0.5)

        for y in range(h):
            dy = y - watch_cy
            dy2 = dy * dy
            for x in range(w):
                dx = x - watch_cx
                r = math.sqrt(dx * dx + dy2)
                if r > case_outer_r + 6.0:
                    continue

                ang = math.atan2(dy, dx)

                if r > case_outer_r:
                    gf = max(0.0, 1.0 - (r - case_outer_r) / 6.0) * (0.32 + 0.45 * glow)
                    self._put_px(
                        buf,
                        w,
                        h,
                        x,
                        y,
                        (int(gold_bright[0] * gf), int(gold_bright[1] * gf), int(gold_bright[2] * gf)),
                        blend_add=True,
                    )
                    continue

                if r >= bezel_inner_r:
                    bezel_span = max(1.0, bezel_outer_r - bezel_inner_r)
                    bezel_norm_r = (r - bezel_inner_r) / bezel_span

                    polish_band = 0.5 + 0.5 * math.cos((bezel_norm_r - 0.38) * math.pi * 2.2)
                    spec_glint = math.exp(-((bezel_norm_r - 0.66) ** 2) / 0.012)
                    ang_sheen = 0.5 + 0.5 * math.cos(ang - 0.55)

                    base_metal = self._lerp_rgb(bronze_dk, gold_mid, 0.35 + 0.65 * ang_sheen)
                    base_metal = self._lerp_rgb(base_metal, gold_bright, polish_band * 0.72)
                    if spec_glint > 0.15:
                        base_metal = self._lerp_rgb(base_metal, gold_hi, min(0.92, spec_glint * 0.88))

                    scroll_a = math.sin(ang * 28.0 + bezel_norm_r * 5.0)
                    scroll_b = math.cos(ang * 14.0 - bezel_norm_r * 8.0)
                    ornament_mask = (0.55 * scroll_a + 0.45 * scroll_b)

                    if 0.14 < bezel_norm_r < 0.86 and ornament_mask > 0.22:
                        raw_ornament = self._lerp_rgb(
                            (20, 118, 122),
                            (95, 222, 218),
                            min(1.0, (ornament_mask - 0.22) / 0.65),
                        )
                        styled_ornament = self.graphics.style_ornament_color(raw_ornament)
                        styled_ornament = self._boost_glow(styled_ornament, glow, (210, 252, 250), 0.9)
                        base_metal = self._lerp_rgb(base_metal, styled_ornament, 0.78)

                    if abs(r - bezel_outer_r) < 1.15 or abs(r - bezel_inner_r) < 1.15:
                        base_metal = gold_hi
                    elif abs(r - (bezel_inner_r + bezel_span * 0.38)) < 0.65:
                        base_metal = self._lerp_rgb(base_metal, gold_hi, 0.65)

                    self._put_px(buf, w, h, x, y, base_metal)
                    continue

                radial_t = max(0.0, min(1.0, r / max(1.0, dial_r)))
                swirl = 0.5 + 0.5 * math.sin(ang * 3.0 + radial_t * 5.0)
                dial_center = dial_pal["center"]
                dial_mid = dial_pal["mid"]
                dial_deep = dial_pal["deep"]
                ring_accent = self._boost_glow(dial_pal["ring"], glow, (255, 255, 255), 0.75)

                if radial_t < 0.55:
                    col = self._lerp_rgb(dial_mid, dial_deep, radial_t / 0.55)
                else:
                    col = self._lerp_rgb(dial_deep, dial_center, (1.0 - radial_t) * 0.35)

                col = self._lerp_rgb(col, ring_accent, swirl * 0.26)
                if abs(r - dial_r * 0.76) < 0.85 or abs(r - dial_r * 0.46) < 0.75:
                    col = self._lerp_rgb(col, gold_mid, 0.72)

                self._put_px(buf, w, h, x, y, col)

        for ux, uy, sz, s_col in self.dial_sparkles:
            sx = int(round(watch_cx + ux * dial_r * 0.90))
            sy = int(round(watch_cy + uy * dial_r * 0.90))
            r_pt = math.hypot(sx - watch_cx, sy - watch_cy)
            if r_pt < dial_r - 2.0:
                tinted_s = self._lerp_rgb(s_col, dial_pal["sparkle_a"], 0.65)
                tinted_s = self._boost_glow(tinted_s, glow, (255, 255, 255), 0.95)
                self._put_px(buf, w, h, sx, sy, tinted_s, blend_add=True)
                if sz >= 2 or glow > 0.35:
                    dim_scale = 0.5 + 0.5 * glow
                    dim = (
                        min(255, int(tinted_s[0] * dim_scale)),
                        min(255, int(tinted_s[1] * dim_scale)),
                        min(255, int(tinted_s[2] * dim_scale)),
                    )
                    for ox, oy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
                        self._put_px(buf, self.w, self.h, sx + ox, sy + oy, dim, blend_add=True)

        mark_tip_col = self._boost_glow((255, 242, 185), glow, (255, 255, 255), 0.9)
        for h_mark in range(2, 8):
            mark_ang = self._hour_to_rad(float(h_mark))
            mx = watch_cx + math.cos(mark_ang) * (dial_r * 0.87)
            my = watch_cy + math.sin(mark_ang) * (dial_r * 0.87)
            tx0 = watch_cx + math.cos(mark_ang) * (dial_r * 0.80)
            ty0 = watch_cy + math.sin(mark_ang) * (dial_r * 0.80)
            tx1 = watch_cx + math.cos(mark_ang) * (dial_r * 0.94)
            ty1 = watch_cy + math.sin(mark_ang) * (dial_r * 0.94)
            self._draw_line_px(buf, tx0, ty0, tx1, ty1, gold_hi, thickness=2)
            self._put_px(buf, self.w, self.h, int(round(mx)), int(round(my)), mark_tip_col)

        crescent_hours = [2.6, 3.8, 5.0, 6.2]
        crescent_ring_r = (bezel_inner_r + bezel_outer_r) * 0.5
        crescent_r = max(7.5, (bezel_outer_r - bezel_inner_r) * 0.42)
        for ch_val in crescent_hours:
            out_ang = self._hour_to_rad(ch_val)
            ccx = watch_cx + math.cos(out_ang) * crescent_ring_r
            ccy = watch_cy + math.sin(out_ang) * crescent_ring_r
            self._draw_crescent_with_star(
                buf=buf,
                cx=ccx,
                cy=ccy,
                r_outer=crescent_r,
                outward_ang=out_ang,
                glow=glow,
            )

        self._draw_compass_subdial_base(
            buf=buf,
            sub_cx=self._geom["sub_cx"],
            sub_cy=self._geom["sub_cy"],
            sub_r=self._geom["sub_r"],
            dial_pal=dial_pal,
            glow=glow,
        )

        header = f"P6\n{w} {h}\n255\n".encode("ascii")
        return header + bytes(buf)


def load_game_data(data_path: Path) -> dict:
    if data_path.exists():
        try:
            with data_path.open("r", encoding="utf-8") as f:
                return json.load(f)
        except Exception:
            pass
    return {
        "game_info": {
            "name": "oclock",
            "version": "0.1.0-alpha",
            "release_date": "2026-12-09",
            "engine": "C++17 / OpenGL 3.3 & GLES 3.0",
            "tagline": {"ar": "", "en": ""},
            "description": {"ar": "", "en": ""},
        },
        "updates": [],
        "help": {"controls": [], "tips": {"ar": [], "en": []}},
    }


def _rgb_to_hex(rgb: tuple[int, int, int]) -> str:
    return f"#{rgb[0]:02x}{rgb[1]:02x}{rgb[2]:02x}"


class WatchSectorWindow:
    """نافذة عرض الساعة الفلكية مع رسم متجهي فائق السرعة للعقارب والبوصلة ولوحة معلومات قابلة للطي."""

    def __init__(self, root: tk.Tk, project_dir: Path) -> None:
        self.root = root
        self.project_dir = project_dir
        self.game_data = load_game_data(self.project_dir / "game_data.json")

        self.root.title("oclock — Astronomical Watch & System Panel")
        self.root.geometry("1280x720")
        self.root.minsize(760, 420)
        self.root.configure(bg="#060a12")

        self.canvas = tk.Canvas(self.root, bg="#060a12", highlightthickness=0, bd=0)
        self.canvas.pack(fill=tk.BOTH, expand=True)

        self.graphics_controller = WatchGraphicsController(initial_tab="startup")
        self.art = PocketWatchSectorArt(
            width=BASE_W,
            height=BASE_H,
            graphics_controller=self.graphics_controller,
        )

        self._bg_photo: tk.PhotoImage | None = None
        self._bg_cache_key: tuple | None = None
        self._start_time: float | None = None
        self._closed: bool = False

        self.system_panel = SystemPanel(
            parent=self.root,
            game_data=self.game_data,
            project_dir=self.project_dir,
            graphics_controller=self.graphics_controller,
            on_toggle_expand=lambda _expanded: self._position_panel(),
            on_close_launcher=self.close_launcher,
        )
        self._updater = SilentUpdater(
            game_dir=str(self.project_dir),
            on_status=lambda msg: self.root.after(0, lambda m=msg: self.system_panel._set_status(m)),
            timeout=5.0,
        )
        self._updater.start_background()

        self.canvas.bind("<Configure>", lambda _e: self._on_resize())
        self._position_panel()

        self._animate()

    def close_launcher(self) -> None:
        if self._closed:
            return
        self._closed = True
        try:
            self.root.destroy()
        except Exception:
            pass

    def _on_resize(self) -> None:
        self._position_panel()
        self._sync_background_image(force=False)

    def _position_panel(self) -> None:
        cw = max(1, self.canvas.winfo_width())
        ch = max(1, self.canvas.winfo_height())
        margin_x = max(14, int(cw * 0.02))
        margin_y = max(18, int(ch * 0.04))

        if not self.system_panel.is_expanded:
            pill_w = max(112, min(156, int(cw * 0.11)))
            pill_h = max(44, min(58, int(ch * 0.075)))
            panel_x = min(cw - pill_w - margin_x, int(cw * 0.68))
            panel_y = max(margin_y, (ch - pill_h) // 2)
            self.system_panel.place(x=panel_x, y=panel_y, width=pill_w, height=pill_h)
        else:
            panel_x = int(cw * 0.44)
            panel_y = margin_y
            panel_w = max(280, cw - panel_x - margin_x)
            panel_h = max(240, ch - margin_y * 2)
            self.system_panel.place(x=panel_x, y=panel_y, width=panel_w, height=panel_h)

    def _sync_background_image(self, force: bool = False) -> None:
        cw = max(1, self.canvas.winfo_width())
        ch = max(1, self.canvas.winfo_height())

        render_w = max(1, (cw + 1) // 2)
        render_h = max(1, (ch + 1) // 2)
        resized = self.art.set_viewport_size(render_w, render_h)

        dial_pal = self.graphics_controller.get_dial_palette()
        glow_bucket = round(self.graphics_controller.launch_glow, 2)

        key = (
            render_w,
            render_h,
            dial_pal["center"],
            dial_pal["mid"],
            dial_pal["deep"],
            dial_pal["ring"],
            dial_pal["sparkle_a"],
            self.graphics_controller.current_theme.ornament_tint,
            glow_bucket,
        )

        if force or resized or self._bg_photo is None or self._bg_cache_key != key:
            ppm_bytes = self.art.render_background_ppm(dial_pal, glow_bucket)
            self._bg_photo = tk.PhotoImage(data=ppm_bytes, format="PPM").zoom(2, 2)
            self._bg_cache_key = key

        if not self.canvas.find_withtag("bg_layer"):
            self.canvas.create_image(0, 0, image=self._bg_photo, anchor="nw", tags="bg_layer")
        else:
            self.canvas.itemconfigure("bg_layer", image=self._bg_photo)

    @staticmethod
    def _hand_polygon_points(
        cx: float,
        cy: float,
        angle_rad: float,
        length: float,
        tail_len: float,
        half_thickness: float,
    ) -> list[float]:
        ux = math.cos(angle_rad)
        uy = math.sin(angle_rad)
        px = -uy * half_thickness
        py = ux * half_thickness

        sx = cx - ux * tail_len
        sy = cy - uy * tail_len
        ex = cx + ux * length
        ey = cy + uy * length

        return [
            sx + px, sy + py,
            ex + px * 0.45, ey + py * 0.45,
            ex + ux * (half_thickness * 1.1), ey + uy * (half_thickness * 1.1),
            ex - px * 0.45, ey - py * 0.45,
            sx - px, sy - py,
        ]

    @staticmethod
    def _compass_arrow_points(
        cx: float,
        cy: float,
        angle_rad: float,
        length: float,
        tail_len: float,
        head_len: float,
        head_half_w: float,
        shaft_half_w: float,
    ) -> list[float]:
        """يبني مضلع سهم بأسلوب سهام ماين كرافت البكسلية: عمود نحيف، رأس مثلثي حاد، وريش ذيل متشعبة."""
        ux = math.cos(angle_rad)
        uy = math.sin(angle_rad)
        nx = -uy
        ny = ux

        # تقريب حواف البكسل لإعطاء طابع حاد ومقصوص بوضوح
        def pt(along: float, perp: float) -> tuple[float, float]:
            px = round((cx + ux * along + nx * perp) * 0.5) * 2.0
            py = round((cy + uy * along + ny * perp) * 0.5) * 2.0
            return px, py

        slim_shaft = max(1.0, shaft_half_w * 0.65)
        sharp_head_w = max(3.6, head_half_w * 0.72)
        sharp_head_len = max(7.0, head_len * 1.05)

        fletch_back = -tail_len * 1.25
        fletch_notch = -tail_len * 0.72
        fletch_front = -tail_len * 0.15
        fletch_w = max(3.0, sharp_head_w * 0.78)

        head_base = max(0.0, length - sharp_head_len)
        head_shoulder = head_base - max(1.0, slim_shaft * 0.6)

        poly = [
            pt(fletch_notch, 0.0),              # شق الريش الداخلي في مؤخرة الذيل
            pt(fletch_back, fletch_w),          # طرف الريشة العلوية الخلفي
            pt(fletch_front, fletch_w),         # حافة الريشة العلوية الأمامية
            pt(fletch_front, slim_shaft),       # التقاء الريشة بالعمود النحيف
            pt(head_shoulder, slim_shaft),      # نهاية العمود قبل الرأس
            pt(head_shoulder, sharp_head_w),    # زاوية الرأس الخلفية العلوية
            pt(length, 0.0),                    # سن السهم المدبب الحاد
            pt(head_shoulder, -sharp_head_w),   # زاوية الرأس الخلفية السفلية
            pt(head_shoulder, -slim_shaft),     # عودة للعمود النحيف
            pt(fletch_front, -slim_shaft),      # التقاء العمود بالريشة السفلية
            pt(fletch_front, -fletch_w),        # حافة الريشة السفلية الأمامية
            pt(fletch_back, -fletch_w),         # طرف الريشة السفلية الخلفي
        ]

        flat_pts: list[float] = []
        for x, y in poly:
            flat_pts.extend((x, y))
        return flat_pts

    def _draw_vector_hands(self, elapsed: float) -> None:
        self.canvas.delete("vec_hands")

        geom = self.art._geom
        watch_cx = geom["watch_cx"] * 2.0
        watch_cy = geom["watch_cy"] * 2.0
        dial_r = geom["dial_r"] * 2.0
        sub_cx = geom["sub_cx"] * 2.0
        sub_cy = geom["sub_cy"] * 2.0
        sub_r = geom["sub_r"] * 2.0

        glow = self.graphics_controller.launch_glow

        # سهم الساعة الصغيرة بأسلوب سهم ماين كرافت البكسلي الحاد
        arrow_pts = self._compass_arrow_points(
            cx=sub_cx,
            cy=sub_cy,
            angle_rad=self.graphics_controller.pointer_rad,
            length=sub_r * 0.82,
            tail_len=sub_r * 0.32,
            head_len=max(8.0, sub_r * 0.34),
            head_half_w=max(4.5, sub_r * 0.17),
            shaft_half_w=max(1.2, sub_r * 0.045),
        )
        arrow_fill = _rgb_to_hex(self.art._boost_glow((245, 212, 118), glow, (255, 253, 232), 0.75))
        arrow_out = _rgb_to_hex(self.art._boost_glow((255, 248, 210), glow, (255, 255, 255), 0.85))
        self.canvas.create_polygon(
            arrow_pts,
            fill=arrow_fill,
            outline=arrow_out,
            width=1,
            tags="vec_hands",
        )

        # عقارب الساعة الكبيرة بنسبة 1:12 وحركة ناعمة
        init_hour_rad = math.radians(-115.0)
        hour_speed = 0.08
        hour_delta = elapsed * hour_speed
        base_rad = init_hour_rad + hour_delta
        minute_rad = base_rad + hour_delta * 12.0

        min_pts = self._hand_polygon_points(
            cx=watch_cx,
            cy=watch_cy,
            angle_rad=minute_rad,
            length=dial_r * 0.90,
            tail_len=dial_r * 0.12,
            half_thickness=1.8,
        )
        min_fill = _rgb_to_hex(self.art._boost_glow((255, 246, 200), glow, (255, 255, 255), 0.9))
        self.canvas.create_polygon(
            min_pts,
            fill=min_fill,
            outline=min_fill,
            width=1,
            tags="vec_hands",
        )

        hour_pts = self._hand_polygon_points(
            cx=watch_cx,
            cy=watch_cy,
            angle_rad=base_rad,
            length=dial_r * 0.70,
            tail_len=dial_r * 0.14,
            half_thickness=2.8,
        )
        hour_fill = _rgb_to_hex(self.art._boost_glow((255, 240, 175), glow, (255, 255, 245), 0.85))
        self.canvas.create_polygon(
            hour_pts,
            fill=hour_fill,
            outline=hour_fill,
            width=1,
            tags="vec_hands",
        )

        pivot_r = max(4.0, dial_r * 0.022)
        self.canvas.create_oval(
            watch_cx - pivot_r,
            watch_cy - pivot_r,
            watch_cx + pivot_r,
            watch_cy + pivot_r,
            fill=min_fill,
            outline="#6b4b18",
            width=1,
            tags="vec_hands",
        )

    def _animate(self) -> None:
        if self._closed:
            return

        now = time.monotonic()
        if self._start_time is None:
            self._start_time = now
        elapsed = now - self._start_time

        self.graphics_controller.update(elapsed)
        self._sync_background_image(force=False)
        self._draw_vector_hands(elapsed)

        if not self._closed:
            self.root.after(16, self._animate)


def main() -> None:
    project_dir = Path(__file__).resolve().parent
    root = tk.Tk()
    _app = WatchSectorWindow(root, project_dir)
    root.mainloop()


if __name__ == "__main__":
    main()