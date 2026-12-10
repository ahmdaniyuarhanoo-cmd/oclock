from __future__ import annotations

import json
import os
import random
import re
import subprocess
import tkinter as tk
from pathlib import Path
from typing import Callable

from graphics_panel import WatchGraphicsController


ARABIC_FORMS = {
    'ا': ('\uFE8D', '\uFE8E', '\uFE8D', '\uFE8E'),
    'أ': ('\uFE83', '\uFE84', '\uFE83', '\uFE84'),
    'إ': ('\uFE87', '\uFE88', '\uFE87', '\uFE88'),
    'آ': ('\uFE81', '\uFE82', '\uFE81', '\uFE82'),
    'ب': ('\uFE8F', '\uFE90', '\uFE91', '\uFE92'),
    'ت': ('\uFE95', '\uFE96', '\uFE97', '\uFE98'),
    'ث': ('\uFE99', '\uFE9A', '\uFE9B', '\uFE9C'),
    'ج': ('\uFE9D', '\uFE9E', '\uFE9F', '\uFEA0'),
    'ح': ('\uFEA1', '\uFEA2', '\uFEA3', '\uFEA4'),
    'خ': ('\uFEA5', '\uFEA6', '\uFEA7', '\uFEA8'),
    'د': ('\uFEA9', '\uFEAA', '\uFEA9', '\uFEAA'),
    'ذ': ('\uFEAB', '\uFEAC', '\uFEAB', '\uFEAC'),
    'ر': ('\uFEAD', '\uFEAE', '\uFEAD', '\uFEAE'),
    'ز': ('\uFEAF', '\uFEB0', '\uFEAF', '\uFEB0'),
    'س': ('\uFEB1', '\uFEB2', '\uFEB3', '\uFEB4'),
    'ش': ('\uFEB5', '\uFEB6', '\uFEB7', '\uFEB8'),
    'ص': ('\uFEB9', '\uFEBA', '\uFEBB', '\uFEBC'),
    'ض': ('\uFEBD', '\uFEBE', '\uFEBF', '\uFEC0'),
    'ط': ('\uFEC1', '\uFEC2', '\uFEC3', '\uFEC4'),
    'ظ': ('\uFEC5', '\uFEC6', '\uFEC7', '\uFEC8'),
    'ع': ('\uFEC9', '\uFECA', '\uFECB', '\uFECC'),
    'غ': ('\uFECD', '\uFECE', '\uFECF', '\uFED0'),
    'ف': ('\uFED1', '\uFED2', '\uFED3', '\uFED4'),
    'ق': ('\uFED5', '\uFED6', '\uFED7', '\uFED8'),
    'ك': ('\uFED9', '\uFEDA', '\uFEDB', '\uFEDC'),
    'ل': ('\uFEDD', '\uFEDE', '\uFEDF', '\uFEE0'),
    'م': ('\uFEE1', '\uFEE2', '\uFEE3', '\uFEE4'),
    'ن': ('\uFEE5', '\uFEE6', '\uFEE7', '\uFEE8'),
    'ه': ('\uFEE9', '\uFEEA', '\uFEEB', '\uFEEC'),
    'و': ('\uFEED', '\uFEEE', '\uFEED', '\uFEEE'),
    'ي': ('\uFEF1', '\uFEF2', '\uFEF3', '\uFEF4'),
    'ى': ('\uFEEF', '\uFEF0', '\uFEEF', '\uFEF0'),
    'ة': ('\uFE93', '\uFE94', '\uFE93', '\uFE94'),
    'ئ': ('\uFE89', '\uFE8A', '\uFE8B', '\uFE8C'),
    'ؤ': ('\uFE85', '\uFE86', '\uFE85', '\uFE86'),
    'ء': ('\uFE80', '\uFE80', '\uFE80', '\uFE80'),
}
NON_JOINING_NEXT = {'ا', 'أ', 'إ', 'آ', 'د', 'ذ', 'ر', 'ز', 'و', 'ؤ', 'ء', 'ة', 'ى'}
ARABIC_PRESENTATION_RE = re.compile(r"[\uFE70-\uFEFF]")
ARABIC_CHAR_RE = re.compile(r"[\u0600-\u06FF\uFE70-\uFEFF]")
TOKEN_SPLIT_RE = re.compile(r"(\s+|[A-Za-z0-9_.\-/+:]+)")


def _reshape_arabic_word(word: str) -> str:
    """يشكّل كلمة عربية واحدة ويعكس ترتيب أحرفها لتظهر بشكل متصل في Tkinter."""
    if ARABIC_PRESENTATION_RE.search(word):
        return word[::-1]

    chars = list(word)
    shaped: list[str] = []
    for i, ch in enumerate(chars):
        if ch not in ARABIC_FORMS:
            shaped.append(ch)
            continue
        prev_joins = (
            i > 0
            and chars[i - 1] in ARABIC_FORMS
            and chars[i - 1] not in NON_JOINING_NEXT
        )
        next_joins = (
            i + 1 < len(chars)
            and chars[i + 1] in ARABIC_FORMS
            and ch not in NON_JOINING_NEXT
        )
        if prev_joins and not next_joins:
            form_idx = 1
        elif not prev_joins and next_joins:
            form_idx = 2
        elif prev_joins and next_joins:
            form_idx = 3
        else:
            form_idx = 0
        shaped.append(ARABIC_FORMS[ch][form_idx])

    return "".join(shaped)[::-1]


def shape_ar_display(text: str, lang: str) -> str:
    """يهيئ النصوص العربية والمختلطة (عربي + إنجليزي/أرقام) للعرض الواضح في Tkinter."""
    if not text or not ARABIC_CHAR_RE.search(text):
        return text

    out_lines: list[str] = []
    for line in text.splitlines():
        if not line.strip():
            out_lines.append("")
            continue

        if not ARABIC_CHAR_RE.search(line):
            out_lines.append(line)
            continue

        tokens = TOKEN_SPLIT_RE.split(line)
        processed_tokens: list[str] = []
        for tok in tokens:
            if not tok:
                continue
            if ARABIC_CHAR_RE.search(tok):
                processed_tokens.append(_reshape_arabic_word(tok))
            else:
                processed_tokens.append(tok)

        processed_tokens.reverse()
        out_lines.append("".join(processed_tokens))

    return "\n".join(out_lines)


class SystemPanel:
    """لوحة معلومات هادئة بزوايا مشطوفة على يمين الساعة الفلكية تقرأ من game_data.json."""

    BG_PANEL = "#07090f"
    BG_CARD = "#0b0e17"
    BORDER_PRIMARY = "#9aa4b2"
    BORDER_SECONDARY = "#5c6573"
    TEXT_MAIN = "#cfd6e0"
    TEXT_DIM = "#8c96a6"
    TEXT_BRIGHT = "#e3e8f0"
    COLLAPSED_TEXT = "#dce4f0"

    LABELS = {
        "ar": {
            "tab_info": "معلومات اللعبة",
            "tab_updates": "التحديثات",
            "tab_help": "المساعدة",
            "tab_worlds": "العوالم",
            "lang_switch": "English",
            "version": "الإصدار",
            "release": "تاريخ الإصدار",
            "engine": "المحرك",
            "controls": "التحكم",
            "tips": "نصائح",
            "new_world": "اسم العالم الجديد",
            "seed": "البذرة",
            "create": "إنشاء",
            "enter": "دخول العالم",
            "launching": "جاري التهيئة...",
            "delete": "حذف",
            "no_worlds": "لا توجد عوالم محفوظة بعد.",
            "engine_missing": "ملف المحرك غير موجود:",
            "engine_launched": "تم تشغيل المحرك:",
            "default_world": "عالم الهلال",
        },
        "en": {
            "tab_info": "Game Info",
            "tab_updates": "Updates",
            "tab_help": "Help",
            "tab_worlds": "Worlds",
            "lang_switch": "العربية",
            "version": "Version",
            "release": "Release Date",
            "engine": "Engine",
            "controls": "Controls",
            "tips": "Tips",
            "new_world": "New world name",
            "seed": "Seed",
            "create": "Create",
            "enter": "Enter World",
            "launching": "Launching...",
            "delete": "Delete",
            "no_worlds": "No saved worlds yet.",
            "engine_missing": "Engine binary not found:",
            "engine_launched": "Launched engine:",
            "default_world": "Crescent World",
        },
    }

    def __init__(
        self,
        parent: tk.Misc,
        game_data: dict,
        project_dir: Path,
        on_lang_change: Callable[[str], None] | None = None,
        graphics_controller: WatchGraphicsController | None = None,
        on_toggle_expand: Callable[[bool], None] | None = None,
        on_close_launcher: Callable[[], None] | None = None,
    ) -> None:
        self.parent = parent
        self.game_data = game_data
        self.project_dir = project_dir
        self.on_lang_change = on_lang_change
        self.graphics_controller = graphics_controller
        self.on_toggle_expand = on_toggle_expand
        self.on_close_launcher = on_close_launcher

        self.lang: str = "ar"
        self.active_tab: str = "info"
        self.is_expanded: bool = False
        self._launching_world: bool = False

        if self.graphics_controller is not None:
            self.graphics_controller.trigger_button_press("startup")

        self.saves_path = self.project_dir / "saved_worlds.json"
        self.engine_path = self.project_dir / "engine_cpp" / "oclock_engine"
        self.worlds: list[dict] = self._load_worlds()
        self.selected_idx: int = 0 if self.worlds else -1
        self.status_text: str = ""

        self.container = tk.Frame(
            self.parent,
            bg=self.BG_PANEL,
            highlightthickness=0,
            bd=0,
        )

        self.frame_canvas = tk.Canvas(
            self.container,
            bg=self.BG_PANEL,
            highlightthickness=0,
            bd=0,
        )
        self.frame_canvas.place(relx=0.0, rely=0.0, relwidth=1.0, relheight=1.0)
        self.frame_canvas.bind("<Configure>", lambda _e: self._draw_chamfer_border())

        self.collapsed_btn = tk.Button(
            self.container,
            text="Panel",
            bg=self.BG_PANEL,
            fg=self.COLLAPSED_TEXT,
            activebackground="#121724",
            activeforeground=self.COLLAPSED_TEXT,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            font=("TkDefaultFont", 12, "bold"),
            cursor="hand2",
            command=self.expand,
        )

        self.content = tk.Frame(
            self.container,
            bg=self.BG_PANEL,
            highlightthickness=0,
            bd=0,
        )

        self._build_header()
        self.body_host = tk.Frame(self.content, bg=self.BG_PANEL, highlightthickness=0, bd=0)
        self.body_host.pack(fill=tk.BOTH, expand=True, pady=(10, 6))

        self.status_lbl = tk.Label(
            self.content,
            text="",
            bg=self.BG_PANEL,
            fg=self.TEXT_DIM,
            font=("TkDefaultFont", 9),
            anchor="e" if self.lang == "ar" else "w",
        )
        self.status_lbl.pack(fill=tk.X)

        self._apply_expanded_state()
        self._render_body()

    def _apply_expanded_state(self) -> None:
        if self.is_expanded:
            self.collapsed_btn.place_forget()
            self.content.place(x=18, y=18, relwidth=1.0, relheight=1.0, width=-36, height=-36)
        else:
            self.content.place_forget()
            self.collapsed_btn.configure(fg=self.COLLAPSED_TEXT, activeforeground=self.COLLAPSED_TEXT)
            self.collapsed_btn.place(x=8, y=8, relwidth=1.0, relheight=1.0, width=-16, height=-16)

    def expand(self) -> None:
        if not self.is_expanded:
            self.is_expanded = True
            self._notify_button_press(self.active_tab)
            self._apply_expanded_state()
            self._render_body()
            if self.on_toggle_expand is not None:
                self.on_toggle_expand(True)

    def collapse(self) -> None:
        if self.is_expanded:
            self.is_expanded = False
            self._notify_button_press("startup")
            self._apply_expanded_state()
            if self.on_toggle_expand is not None:
                self.on_toggle_expand(False)

    def _notify_button_press(self, tab_key: str | None = None) -> None:
        if self.graphics_controller is not None:
            self.graphics_controller.trigger_button_press(tab_key or self.active_tab)

    def place(self, **kwargs) -> None:
        self.container.place(**kwargs)
        self.container.lift()

    def place_forget(self) -> None:
        self.container.place_forget()

    def set_lang(self, lang: str) -> None:
        if lang in ("ar", "en") and lang != self.lang:
            self.lang = lang
            self._rebuild_header_labels()
            self._render_body()

    def _tr(self, key: str) -> str:
        if key == "lang_switch" and self.lang == "en":
            return shape_ar_display("العربية", "ar")
        raw = self.LABELS.get(self.lang, self.LABELS["en"]).get(key, key)
        return shape_ar_display(raw, self.lang)

    def _loc(self, val: dict | str | None, fallback: str = "") -> str:
        if isinstance(val, str):
            return shape_ar_display(val, self.lang)
        if isinstance(val, dict):
            chosen = val.get(self.lang) or val.get("en") or val.get("ar") or fallback
            return shape_ar_display(str(chosen), self.lang)
        return shape_ar_display(fallback, self.lang)

    def _set_status(self, msg: str) -> None:
        self.status_text = shape_ar_display(msg, self.lang)
        self.status_lbl.configure(
            text=self.status_text,
            anchor="e" if self.lang == "ar" else "w",
        )

    def _load_worlds(self) -> list[dict]:
        if self.saves_path.exists():
            try:
                with self.saves_path.open("r", encoding="utf-8") as f:
                    data = json.load(f)
                    if isinstance(data, list) and data:
                        return data
            except Exception:
                pass
        return [
            {
                "name": self.LABELS["ar"]["default_world"],
                "seed": 2026,
                "last_played": "2026-12-09",
            }
        ]

    def _save_worlds(self) -> None:
        try:
            with self.saves_path.open("w", encoding="utf-8") as f:
                json.dump(self.worlds, f, ensure_ascii=False, indent=2)
        except Exception as exc:
            self._set_status(f"Error: {exc}")

    def _draw_chamfer_border(self) -> None:
        """يرسم إطاراً هندسياً بزوايا مشطوفة بلون أسود داكن محاط بخطوط فضية مطفأة بدون توهج."""
        w = max(20, self.frame_canvas.winfo_width())
        h = max(20, self.frame_canvas.winfo_height())
        self.frame_canvas.delete("all")

        c = min(14 if not self.is_expanded else 16, w // 8, h // 8)
        outer_pts = [
            c, 1,
            w - 1 - c, 1,
            w - 1, 1 + c,
            w - 1, h - 1 - c,
            w - 1 - c, h - 1,
            c, h - 1,
            1, h - 1 - c,
            1, 1 + c,
        ]
        self.frame_canvas.create_polygon(
            outer_pts,
            fill=self.BG_PANEL,
            outline=self.BORDER_PRIMARY,
            width=1,
        )

        pad = 5 if not self.is_expanded else 6
        ic = max(4, c - 4)
        if w > pad * 2 + ic * 2 and h > pad * 2 + ic * 2:
            inner_pts = [
                pad + ic, pad,
                w - pad - ic, pad,
                w - pad, pad + ic,
                w - pad, h - pad - ic,
                w - pad - ic, h - pad,
                pad + ic, h - pad,
                pad, h - pad - ic,
                pad, pad + ic,
            ]
            self.frame_canvas.create_polygon(
                inner_pts,
                fill="",
                outline=self.BORDER_SECONDARY,
                width=1,
            )

    def _build_header(self) -> None:
        self.header_bar = tk.Frame(self.content, bg=self.BG_PANEL, highlightthickness=0, bd=0)
        self.header_bar.pack(fill=tk.X)

        self.tab_buttons: dict[str, tk.Button] = {}
        for tab_key in ("info", "updates", "help", "worlds"):
            btn = tk.Button(
                self.header_bar,
                relief=tk.FLAT,
                highlightthickness=0,
                bd=0,
                padx=10,
                pady=4,
                font=("TkDefaultFont", 10, "bold"),
                command=lambda k=tab_key: self._select_tab(k),
            )
            btn.pack(side=tk.LEFT, padx=(0, 6))
            self.tab_buttons[tab_key] = btn

        self.collapse_btn = tk.Button(
            self.header_bar,
            text="—",
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            padx=8,
            pady=3,
            bg=self.BG_CARD,
            fg=self.TEXT_DIM,
            activebackground="#141926",
            activeforeground=self.TEXT_BRIGHT,
            font=("TkDefaultFont", 10, "bold"),
            command=self.collapse,
        )
        self.collapse_btn.pack(side=tk.RIGHT, padx=(6, 0))

        self.lang_btn = tk.Button(
            self.header_bar,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            padx=10,
            pady=4,
            bg=self.BG_CARD,
            fg=self.TEXT_MAIN,
            activebackground="#141926",
            activeforeground=self.TEXT_BRIGHT,
            font=("TkDefaultFont", 10),
            command=self._toggle_lang,
        )
        self.lang_btn.pack(side=tk.RIGHT)

        tk.Frame(self.content, bg=self.BORDER_SECONDARY, height=1, highlightthickness=0, bd=0).pack(
            fill=tk.X, pady=(8, 0)
        )
        self._rebuild_header_labels()

    def _rebuild_header_labels(self) -> None:
        tab_label_map = {
            "info": "tab_info",
            "updates": "tab_updates",
            "help": "tab_help",
            "worlds": "tab_worlds",
        }
        for key, btn in self.tab_buttons.items():
            is_active = key == self.active_tab
            btn.configure(
                text=self._tr(tab_label_map[key]),
                bg="#141926" if is_active else self.BG_CARD,
                fg=self.TEXT_BRIGHT if is_active else self.TEXT_DIM,
                activebackground="#141926",
                activeforeground=self.TEXT_BRIGHT,
            )
        self.lang_btn.configure(text=self._tr("lang_switch"))

    def _toggle_lang(self) -> None:
        self._notify_button_press(self.active_tab)
        self.lang = "en" if self.lang == "ar" else "ar"
        self._rebuild_header_labels()
        self._render_body()
        if self.on_lang_change is not None:
            self.on_lang_change(self.lang)

    def _select_tab(self, tab_key: str) -> None:
        self.active_tab = tab_key
        self._notify_button_press(tab_key)
        self._rebuild_header_labels()
        self._render_body()

    def _clear_body(self) -> None:
        for child in self.body_host.winfo_children():
            child.destroy()

    def _make_text_box(self) -> tk.Text:
        align = tk.RIGHT if self.lang == "ar" else tk.LEFT
        txt = tk.Text(
            self.body_host,
            bg=self.BG_PANEL,
            fg=self.TEXT_MAIN,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            wrap=tk.WORD,
            padx=6,
            pady=6,
            font=("TkDefaultFont", 11),
            selectbackground="#1a2030",
            selectforeground=self.TEXT_BRIGHT,
        )
        txt.pack(fill=tk.BOTH, expand=True)
        txt.tag_configure(
            "heading",
            foreground=self.TEXT_BRIGHT,
            font=("TkDefaultFont", 13, "bold"),
            justify=align,
        )
        txt.tag_configure(
            "meta",
            foreground=self.TEXT_DIM,
            font=("TkDefaultFont", 10),
            justify=align,
        )
        txt.tag_configure(
            "body",
            foreground=self.TEXT_MAIN,
            font=("TkDefaultFont", 11),
            justify=align,
        )
        return txt

    def _render_body(self) -> None:
        self._clear_body()
        if self.active_tab == "info":
            self._render_game_info()
        elif self.active_tab == "updates":
            self._render_updates()
        elif self.active_tab == "help":
            self._render_help()
        elif self.active_tab == "worlds":
            self._render_worlds()

    def _render_game_info(self) -> None:
        txt = self._make_text_box()
        info = self.game_data.get("game_info", {})

        name = str(info.get("name", "oclock")).upper()
        version = str(info.get("version", ""))
        release = str(info.get("release_date", ""))
        engine = str(info.get("engine", ""))
        tagline = self._loc(info.get("tagline"))
        desc = self._loc(info.get("description"))

        txt.insert(tk.END, f"{name}\n", "heading")
        if tagline:
            txt.insert(tk.END, f"{tagline}\n\n", "body")

        meta_lines = [
            f"{self._tr('version')}: {version}",
            f"{self._tr('release')}: {release}",
            f"{self._tr('engine')}: {engine}",
        ]
        txt.insert(tk.END, shape_ar_display("  |  ".join(meta_lines), self.lang) + "\n\n", "meta")

        if desc:
            txt.insert(tk.END, f"{desc}\n", "body")

        txt.configure(state=tk.DISABLED)

    def _render_updates(self) -> None:
        txt = self._make_text_box()
        for upd in self.game_data.get("updates", []):
            ver = str(upd.get("version", ""))
            date = str(upd.get("date", ""))
            title = self._loc(upd.get("title"))

            txt.insert(tk.END, f"{ver}  ({date})\n", "meta")
            txt.insert(tk.END, f"{title}\n\n", "heading")

            changes = upd.get("changes", {})
            items = changes.get(self.lang) or changes.get("en") or []
            for item in items:
                line = shape_ar_display(f"• {item}", self.lang)
                txt.insert(tk.END, f"{line}\n\n", "body")

        txt.configure(state=tk.DISABLED)

    def _render_help(self) -> None:
        txt = self._make_text_box()
        help_data = self.game_data.get("help", {})

        txt.insert(tk.END, f"{self._tr('controls')}\n\n", "heading")
        for ctrl in help_data.get("controls", []):
            key_str = str(ctrl.get("key", ""))
            act_str = self._loc(ctrl.get("action"))
            txt.insert(tk.END, f"[{key_str}]  —  {act_str}\n\n", "body")

        tips_obj = help_data.get("tips", {})
        tips = tips_obj.get(self.lang) or tips_obj.get("en") or []
        if tips:
            txt.insert(tk.END, f"\n{self._tr('tips')}\n\n", "heading")
            for tip in tips:
                txt.insert(tk.END, f"{shape_ar_display(f'- {tip}', self.lang)}\n\n", "body")

        txt.configure(state=tk.DISABLED)

    def _render_worlds(self) -> None:
        anchor_side = "e" if self.lang == "ar" else "w"

        create_row = tk.Frame(self.body_host, bg=self.BG_CARD, highlightthickness=0, bd=0, padx=8, pady=8)
        create_row.pack(fill=tk.X, pady=(0, 8))

        name_entry = tk.Entry(
            create_row,
            bg=self.BG_PANEL,
            fg=self.TEXT_BRIGHT,
            insertbackground=self.TEXT_MAIN,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            justify=tk.RIGHT if self.lang == "ar" else tk.LEFT,
            font=("TkDefaultFont", 10),
        )
        name_entry.insert(0, self._tr("new_world"))
        name_entry.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=(0, 6), ipady=4)

        tk.Label(
            create_row,
            text=self._tr("seed"),
            bg=self.BG_CARD,
            fg=self.TEXT_DIM,
            font=("TkDefaultFont", 9),
        ).pack(side=tk.LEFT, padx=(0, 4))

        seed_entry = tk.Entry(
            create_row,
            width=8,
            bg=self.BG_PANEL,
            fg=self.TEXT_MAIN,
            insertbackground=self.TEXT_MAIN,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            font=("TkDefaultFont", 10),
        )
        seed_entry.insert(0, str(random.randint(1000, 99999)))
        seed_entry.pack(side=tk.LEFT, padx=(0, 6), ipady=4)

        def add_world() -> None:
            self._notify_button_press("worlds")
            w_name = name_entry.get().strip()
            if not w_name or w_name == self._tr("new_world"):
                w_name = f"World {len(self.worlds) + 1}"
            try:
                w_seed = int(seed_entry.get().strip())
            except ValueError:
                w_seed = random.randint(1000, 999999)
            self.worlds.append({"name": w_name, "seed": w_seed, "last_played": "2026-12-10"})
            self.selected_idx = len(self.worlds) - 1
            self._save_worlds()
            self._render_body()

        tk.Button(
            create_row,
            text=self._tr("create"),
            bg="#141926",
            fg=self.TEXT_BRIGHT,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            padx=10,
            pady=4,
            font=("TkDefaultFont", 10),
            command=add_world,
        ).pack(side=tk.LEFT)

        list_box = tk.Frame(self.body_host, bg=self.BG_PANEL, highlightthickness=0, bd=0)
        list_box.pack(fill=tk.BOTH, expand=True, pady=(0, 8))

        if not self.worlds:
            tk.Label(
                list_box,
                text=self._tr("no_worlds"),
                bg=self.BG_PANEL,
                fg=self.TEXT_DIM,
                font=("TkDefaultFont", 10),
                anchor=anchor_side,
                pady=16,
            ).pack(fill=tk.X)
        else:
            for idx, item in enumerate(self.worlds):
                is_sel = idx == self.selected_idx
                row = tk.Frame(
                    list_box,
                    bg="#121724" if is_sel else self.BG_CARD,
                    highlightbackground=self.BORDER_PRIMARY if is_sel else self.BORDER_SECONDARY,
                    highlightthickness=1,
                    bd=0,
                    padx=10,
                    pady=6,
                )
                row.pack(fill=tk.X, pady=3)

                w_label = shape_ar_display(str(item.get("name", "World")), self.lang)
                sub_label = shape_ar_display(f"{self._tr('seed')}: {item.get('seed', 2026)}", self.lang)
                lbl_a = tk.Label(
                    row,
                    text=w_label,
                    bg=row["bg"],
                    fg=self.TEXT_BRIGHT if is_sel else self.TEXT_MAIN,
                    font=("TkDefaultFont", 11, "bold" if is_sel else "normal"),
                    anchor=anchor_side,
                )
                lbl_a.pack(fill=tk.X)
                lbl_b = tk.Label(
                    row,
                    text=sub_label,
                    bg=row["bg"],
                    fg=self.TEXT_DIM,
                    font=("TkDefaultFont", 9),
                    anchor=anchor_side,
                )
                lbl_b.pack(fill=tk.X)

                for wdg in (row, lbl_a, lbl_b):
                    wdg.bind("<Button-1>", lambda _e, i=idx: self._select_world(i))

        action_row = tk.Frame(self.body_host, bg=self.BG_PANEL, highlightthickness=0, bd=0)
        action_row.pack(fill=tk.X)

        tk.Button(
            action_row,
            text=self._tr("delete"),
            bg=self.BG_CARD,
            fg=self.TEXT_DIM,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            padx=12,
            pady=5,
            font=("TkDefaultFont", 10),
            command=self._delete_selected_world,
        ).pack(side=tk.LEFT)

        enter_label = self._tr("launching") if self._launching_world else self._tr("enter")
        tk.Button(
            action_row,
            text=enter_label,
            bg="#151b2b",
            fg=self.TEXT_BRIGHT,
            relief=tk.FLAT,
            highlightthickness=0,
            bd=0,
            padx=16,
            pady=5,
            font=("TkDefaultFont", 10, "bold"),
            state=tk.DISABLED if self._launching_world else tk.NORMAL,
            command=self._launch_selected_world,
        ).pack(side=tk.RIGHT)

    def _select_world(self, idx: int) -> None:
        if self._launching_world:
            return
        self._notify_button_press("worlds")
        self.selected_idx = idx
        self._render_body()

    def _delete_selected_world(self) -> None:
        if self._launching_world:
            return
        self._notify_button_press("worlds")
        if 0 <= self.selected_idx < len(self.worlds):
            self.worlds.pop(self.selected_idx)
            self.selected_idx = min(self.selected_idx, len(self.worlds) - 1) if self.worlds else -1
            self._save_worlds()
            self._render_body()

    def _spawn_engine_process(self, world: dict) -> None:
        self._launching_world = False

        if not self.engine_path.exists():
            self._render_body()
            self._set_status(f"{self._tr('engine_missing')} {self.engine_path}")
            return

        cmd = [
            str(self.engine_path),
            "--seed",
            str(world.get("seed", 2026)),
            "--world",
            str(world.get("name", "default")),
        ]
        try:
            os.chmod(self.engine_path, 0o755)
            subprocess.Popen(cmd, cwd=str(self.engine_path.parent))
            if self.on_close_launcher is not None:
                self.on_close_launcher()
        except Exception as exc:
            self._render_body()
            self._set_status(f"Launch error: {exc}")

    def _launch_selected_world(self) -> None:
        if self._launching_world or not (0 <= self.selected_idx < len(self.worlds)):
            return
        world = dict(self.worlds[self.selected_idx])
        self._launching_world = True
        self._render_body()

        if self.graphics_controller is not None:
            self.graphics_controller.start_launch_sequence(lambda w=world: self._spawn_engine_process(w))
        else:
            self._spawn_engine_process(world)