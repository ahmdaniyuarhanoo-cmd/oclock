from __future__ import annotations

import math
import random
from dataclasses import dataclass


@dataclass(frozen=True)
class TabTheme:
    """إعدادات الألوان الديناميكية والاتجاه البوصلي لكل تبويب."""

    dial_center: tuple[int, int, int]
    dial_mid: tuple[int, int, int]
    dial_deep: tuple[int, int, int]
    ring_accent: tuple[int, int, int]
    sparkle_a: tuple[int, int, int]
    sparkle_b: tuple[int, int, int]
    ornament_tint: tuple[float, float, float]  # معامل مزج النقوش (1.0 = أزرق، 0.0 = رمادي)
    pointer_deg: float


class WatchGraphicsController:
    """يتحكم في المؤثرات اللونية الديناميكية وبوصلة الساعة وتوهج ما قبل التشغيل."""

    FLASH_DURATION = 0.25
    LAUNCH_GLOW_DURATION = 0.80
    TRANSITION_SPEED = 4.2
    POINTER_SMOOTH_SPEED = 7.5

    ROYAL_PURPLE_CENTER = (182, 95, 255)
    ROYAL_PURPLE_MID = (104, 34, 196)
    ROYAL_PURPLE_DEEP = (38, 10, 88)
    BLUISH_STARDUST = (135, 215, 255)

    THEMES: dict[str, TabTheme] = {
        # أزرق فاتح جليدي لمعلومات اللعبة — السهم لليمين (0°)
        "info": TabTheme(
            dial_center=(145, 232, 255),
            dial_mid=(54, 156, 224),
            dial_deep=(18, 66, 138),
            ring_accent=(170, 235, 255),
            sparkle_a=(225, 248, 255),
            sparkle_b=(120, 220, 255),
            ornament_tint=(1.0, 1.0, 1.0),
            pointer_deg=0.0,
        ),
        # أبيض متوهج للتحديثات — السهم للأسفل (+90°)
        "updates": TabTheme(
            dial_center=(250, 252, 255),
            dial_mid=(186, 198, 218),
            dial_deep=(92, 104, 126),
            ring_accent=(238, 243, 252),
            sparkle_a=(255, 255, 255),
            sparkle_b=(205, 222, 245),
            ornament_tint=(0.82, 0.88, 0.96),
            pointer_deg=90.0,
        ),
        # أخضر فلكي للمساعدة — السهم لليسار (180°)
        "help": TabTheme(
            dial_center=(120, 245, 195),
            dial_mid=(28, 152, 118),
            dial_deep=(10, 62, 52),
            ring_accent=(140, 242, 205),
            sparkle_a=(180, 255, 225),
            sparkle_b=(110, 220, 235),
            ornament_tint=(0.75, 0.96, 0.86),
            pointer_deg=180.0,
        ),
        # أسود عميق ونقوش رمادية للعوالم — السهم للأعلى (-90°)
        "worlds": TabTheme(
            dial_center=(28, 32, 42),
            dial_mid=(13, 16, 24),
            dial_deep=(5, 7, 11),
            ring_accent=(125, 132, 144),
            sparkle_a=(175, 182, 196),
            sparkle_b=(125, 134, 150),
            ornament_tint=(0.0, 0.0, 0.0),
            pointer_deg=-90.0,
        ),
    }

    def __init__(self, initial_tab: str = "info", seed: int = 20261210) -> None:
        self.active_tab: str = initial_tab if initial_tab in self.THEMES else "info"
        self.target_theme: TabTheme = self.THEMES[self.active_tab]
        self.current_theme: TabTheme = self.target_theme

        self.pointer_rad: float = math.radians(self.target_theme.pointer_deg)
        self._flash_remaining: float = 0.0
        self._last_sim_time: float | None = None
        self._rng = random.Random(seed)

        # حالة توهج ما قبل دخول العالم (0.0 -> 1.0 خلال 0.8s ثم يعود إلى 0.0)
        self._launch_active: bool = False
        self._launch_elapsed: float = 0.0
        self._launch_complete_fired: bool = False
        self._on_launch_complete = None
        self.launch_glow: float = 0.0

        self.stardust_particles: list[tuple[float, float, float, float]] = [
            (
                self._rng.uniform(-0.88, 0.88),
                self._rng.uniform(-0.88, 0.88),
                self._rng.uniform(0.5, 1.0),
                self._rng.uniform(0.0, math.tau),
            )
            for _ in range(44)
        ]

    @staticmethod
    def _lerp(a: float, b: float, t: float) -> float:
        t = max(0.0, min(1.0, t))
        return a + (b - a) * t

    @staticmethod
    def _normalize_angle_diff(target: float, current: float) -> float:
        """يحسب أقصر فرق زاوي بين زاويتين بالراديان ضمن [-pi, pi]."""
        return (target - current + math.pi) % math.tau - math.pi

    @classmethod
    def _lerp_rgb(
        cls,
        c0: tuple[int, int, int],
        c1: tuple[int, int, int],
        t: float,
    ) -> tuple[int, int, int]:
        return (
            int(round(cls._lerp(c0[0], c1[0], t))),
            int(round(cls._lerp(c0[1], c1[1], t))),
            int(round(cls._lerp(c0[2], c1[2], t))),
        )

    @classmethod
    def _lerp_tint(
        cls,
        t0: tuple[float, float, float],
        t1: tuple[float, float, float],
        t: float,
    ) -> tuple[float, float, float]:
        return (
            cls._lerp(t0[0], t1[0], t),
            cls._lerp(t0[1], t1[1], t),
            cls._lerp(t0[2], t1[2], t),
        )

    def trigger_button_press(self, tab_key: str | None = None) -> None:
        """يُستدعى عند أي نقرة زر في SystemPanel لبدء نبضة البنفسجي الملكي وتوجيه السهم."""
        if tab_key and tab_key in self.THEMES:
            self.active_tab = tab_key
            self.target_theme = self.THEMES[tab_key]
        self._flash_remaining = self.FLASH_DURATION

    def start_launch_sequence(self, on_complete) -> None:
        """يبدأ توهج ما قبل دخول العالم من 0.0 إلى 1.0 خلال 0.8 ثانية ثم يستدعي on_complete."""
        self._launch_active = True
        self._launch_elapsed = 0.0
        self._launch_complete_fired = False
        self._on_launch_complete = on_complete
        self.launch_glow = 0.0

    def update(self, time_sec: float) -> None:
        """يحدّث زمن النبضة والانتقال التدريجي للألوان وزاوية السهم وتوهج ما قبل التشغيل."""
        if self._last_sim_time is None:
            dt = 0.0
        else:
            dt = max(0.0, min(0.1, time_sec - self._last_sim_time))
        self._last_sim_time = time_sec

        if self._flash_remaining > 0.0:
            self._flash_remaining = max(0.0, self._flash_remaining - dt)

        alpha = 1.0 - math.exp(-self.TRANSITION_SPEED * dt) if dt > 0.0 else 1.0
        cur = self.current_theme
        tgt = self.target_theme

        self.current_theme = TabTheme(
            dial_center=self._lerp_rgb(cur.dial_center, tgt.dial_center, alpha),
            dial_mid=self._lerp_rgb(cur.dial_mid, tgt.dial_mid, alpha),
            dial_deep=self._lerp_rgb(cur.dial_deep, tgt.dial_deep, alpha),
            ring_accent=self._lerp_rgb(cur.ring_accent, tgt.ring_accent, alpha),
            sparkle_a=self._lerp_rgb(cur.sparkle_a, tgt.sparkle_a, alpha),
            sparkle_b=self._lerp_rgb(cur.sparkle_b, tgt.sparkle_b, alpha),
            ornament_tint=self._lerp_tint(cur.ornament_tint, tgt.ornament_tint, alpha),
            pointer_deg=tgt.pointer_deg,
        )

        target_rad = math.radians(tgt.pointer_deg)
        ptr_alpha = 1.0 - math.exp(-self.POINTER_SMOOTH_SPEED * dt) if dt > 0.0 else 1.0
        delta_rad = self._normalize_angle_diff(target_rad, self.pointer_rad)
        self.pointer_rad += delta_rad * ptr_alpha

        if self._launch_active:
            self._launch_elapsed += dt
            progress = min(1.0, self._launch_elapsed / self.LAUNCH_GLOW_DURATION)
            # تصاعد ناعم من 0.0 إلى 1.0
            self.launch_glow = progress * progress * (3.0 - 2.0 * progress)
            if progress >= 1.0 and not self._launch_complete_fired:
                self._launch_complete_fired = True
                self._launch_active = False
                self.launch_glow = 0.0
                cb = self._on_launch_complete
                self._on_launch_complete = None
                if callable(cb):
                    cb()
        else:
            self.launch_glow = 0.0

    @property
    def flash_strength(self) -> float:
        """شدة وميض البنفسجي الملكي الحالية بين 0.0 و 1.0."""
        if self._flash_remaining <= 0.0:
            return 0.0
        norm = self._flash_remaining / self.FLASH_DURATION
        return norm * norm

    def get_dial_palette(self) -> dict[str, tuple[int, int, int]]:
        """يعيد ألوان ميناء الساعة الكبيرة والصغيرة بعد دمج نبضة الضغط الفورية."""
        theme = self.current_theme
        flash = self.flash_strength
        if flash <= 0.0:
            return {
                "center": theme.dial_center,
                "mid": theme.dial_mid,
                "deep": theme.dial_deep,
                "ring": theme.ring_accent,
                "sparkle_a": theme.sparkle_a,
                "sparkle_b": theme.sparkle_b,
            }

        return {
            "center": self._lerp_rgb(theme.dial_center, self.ROYAL_PURPLE_CENTER, flash),
            "mid": self._lerp_rgb(theme.dial_mid, self.ROYAL_PURPLE_MID, flash),
            "deep": self._lerp_rgb(theme.dial_deep, self.ROYAL_PURPLE_DEEP, flash),
            "ring": self._lerp_rgb(theme.ring_accent, self.BLUISH_STARDUST, flash * 0.85),
            "sparkle_a": self._lerp_rgb(theme.sparkle_a, self.BLUISH_STARDUST, flash),
            "sparkle_b": self._lerp_rgb(theme.sparkle_b, self.ROYAL_PURPLE_CENTER, flash * 0.7),
        }

    def style_ornament_color(self, blue_ornament: tuple[int, int, int]) -> tuple[int, int, int]:
        """يحوّل لون النقوش داخل الحلقة المعدنية إلى رمادي في تبويب العوالم أو يمزجه حسب التبويب."""
        r, g, b = blue_ornament
        gray_val = int(round(0.299 * r + 0.587 * g + 0.114 * b))
        gray_rgb = (gray_val, gray_val, gray_val)

        tr, tg, tb = self.current_theme.ornament_tint
        return (
            int(round(gray_rgb[0] + (r - gray_rgb[0]) * tr)),
            int(round(gray_rgb[1] + (g - gray_rgb[1]) * tg)),
            int(round(gray_rgb[2] + (b - gray_rgb[2]) * tb)),
        )