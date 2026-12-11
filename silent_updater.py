import os
from updater import SilentUpdater


class SystemPanel:
    """لوحة النظام وتعرض إشعاراً صغيراً هادئاً في أسفلها دون إزعاج."""

    def __init__(self, status_label_widget=None) -> None:
        self.status_label_widget = status_label_widget
        self.status_text = ""

    def set_quiet_status(self, text: str) -> None:
        self.status_text = text
        if self.status_label_widget is not None:
            try:
                root = self.status_label_widget.winfo_toplevel()
                root.after(0, lambda t=text: self.status_label_widget.config(text=t))
            except Exception:
                try:
                    self.status_label_widget.config(text=text)
                except Exception:
                    pass


def start_silent_game_updater(game_dir: str, system_panel: SystemPanel) -> SilentUpdater:
    """يشغّل أداة التحديث الصامتة في الخلفية ويربط رسائلها بأسفل SystemPanel."""
    updater = SilentUpdater(
        game_dir=game_dir,
        on_status=system_panel.set_quiet_status,
        timeout=5.0,
    )
    updater.start_background()
    return updater


# مثال استدعاء داخل دالة main() في launcher.py:
# GAME_DIR = os.path.dirname(os.path.abspath(__file__))
# panel = SystemPanel(quiet_status_label)
# start_silent_game_updater(GAME_DIR, panel)