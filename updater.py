import json
import os
import platform
import shutil
import tarfile
import tempfile
import threading
import urllib.error
import urllib.request
import zipfile
from typing import Any, Callable, Dict, Optional, Tuple


def _parse_version_tuple(ver: str) -> Tuple[int, ...]:
    """يحوّل نص إصدار مثل '0.1.2' أو 'v0.2.0-alpha' إلى tuple للمقارنة الآمنة."""
    clean = ver.strip().lstrip("vV")
    core = clean.split("-", 1)[0]
    parts = []
    for token in core.split("."):
        digits = "".join(ch for ch in token if ch.isdigit())
        if digits:
            parts.append(int(digits))
    return tuple(parts)


def _is_remote_newer(local_ver: str, remote_ver: str) -> bool:
    """يعيد True إذا اختلف الإصدار وكان البعيد أحدث، أو اختلف صراحةً عند تعذّر التحليل الرقمي."""
    local_s = (local_ver or "").strip()
    remote_s = (remote_ver or "").strip()
    if not remote_s or remote_s == local_s:
        return False

    lt = _parse_version_tuple(local_s)
    rt = _parse_version_tuple(remote_s)
    if lt and rt and lt != rt:
        return rt > lt
    return True


def _detect_platform_key() -> str:
    sys_name = platform.system().lower()
    if "android" in sys_name or "ANDROID_ROOT" in os.environ:
        return "android"
    if "windows" in sys_name:
        return "windows"
    return "linux"


def _select_download_entry(remote_data: Dict[str, Any]) -> Optional[Dict[str, Any]]:
    """يختار مدخل التحميل المطابق لنظام التشغيل الحالي من قائمة downloads."""
    downloads = remote_data.get("downloads")
    if not isinstance(downloads, list) or not downloads:
        return None

    plat = _detect_platform_key()
    for item in downloads:
        if not isinstance(item, dict):
            continue
        item_plat = str(item.get("platform", "")).strip().lower()
        item_os = str(item.get("os", "")).strip().lower()
        if plat in (item_plat, item_os):
            return item

    for item in downloads:
        if isinstance(item, dict) and item.get("url"):
            return item
    return None


def _safe_extract_archive(archive_path: str, dest_dir: str, protected_names: set[str]) -> None:
    """يفك ضغط .tar.gz أو .zip بأمان مع حماية الملفات المستثناة من الكتابة فوقها."""
    lower_name = archive_path.lower()
    real_dest = os.path.realpath(dest_dir)

    if lower_name.endswith((".tar.gz", ".tgz", ".tar")):
        with tarfile.open(archive_path, "r:*") as tf:
            for member in tf.getmembers():
                norm_rel = os.path.normpath(member.name).lstrip("/")
                if not norm_rel or norm_rel.startswith(".."):
                    continue
                base_name = os.path.basename(norm_rel)
                if base_name in protected_names or norm_rel in protected_names:
                    continue
                target_path = os.path.realpath(os.path.join(real_dest, norm_rel))
                if not (target_path == real_dest or target_path.startswith(real_dest + os.sep)):
                    continue
                if member.isdir():
                    os.makedirs(target_path, exist_ok=True)
                elif member.isfile():
                    os.makedirs(os.path.dirname(target_path), exist_ok=True)
                    src = tf.extractfile(member)
                    if src is not None:
                        with src, open(target_path, "wb") as dst:
                            shutil.copyfileobj(src, dst)
                        if member.mode & 0o111:
                            try:
                                os.chmod(target_path, member.mode | 0o755)
                            except OSError:
                                pass

    elif lower_name.endswith(".zip"):
        with zipfile.ZipFile(archive_path, "r") as zf:
            for info in zf.infolist():
                norm_rel = os.path.normpath(info.filename).lstrip("/")
                if not norm_rel or norm_rel.startswith(".."):
                    continue
                base_name = os.path.basename(norm_rel)
                if base_name in protected_names or norm_rel in protected_names:
                    continue
                target_path = os.path.realpath(os.path.join(real_dest, norm_rel))
                if not (target_path == real_dest or target_path.startswith(real_dest + os.sep)):
                    continue
                if info.is_dir():
                    os.makedirs(target_path, exist_ok=True)
                else:
                    os.makedirs(os.path.dirname(target_path), exist_ok=True)
                    with zf.open(info, "r") as src, open(target_path, "wb") as dst:
                        shutil.copyfileobj(src, dst)


def _fetch_json(url: str, timeout: float = 5.0) -> Optional[Dict[str, Any]]:
    req = urllib.request.Request(
        url,
        headers={"User-Agent": "oclock-silent-updater/1.0"}
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode("utf-8")
        data = json.loads(raw)
        return data if isinstance(data, dict) else None


def _download_file(url: str, dest_file: str, timeout: float = 5.0) -> None:
    req = urllib.request.Request(
        url,
        headers={"User-Agent": "oclock-silent-updater/1.0"}
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp, open(dest_file, "wb") as out:
        shutil.copyfileobj(resp, out)


class SilentUpdater:
    """أداة تحديث تلقائي صامتة تعمل في خيط خلفي وتبلّغ SystemPanel بالحالة."""

    def __init__(
        self,
        game_dir: str,
        on_status: Optional[Callable[[str], None]] = None,
        timeout: float = 5.0,
    ) -> None:
        self.game_dir = os.path.abspath(game_dir)
        self.on_status = on_status
        self.timeout = timeout
        self._thread: Optional[threading.Thread] = None

    def _emit(self, message: str) -> None:
        if self.on_status is not None:
            try:
                self.on_status(message)
            except Exception:
                pass

    def start_background(self) -> threading.Thread:
        """يبدأ الفحص والتحديث في خيط daemon منفصل دون تعطيل واجهة المشغّل."""
        t = threading.Thread(target=self.run_once, name="SilentUpdaterThread", daemon=True)
        self._thread = t
        t.start()
        return t

    def run_once(self) -> bool:
        """ينفّذ دورة فحص وتحديث كاملة؛ يعيد True إذا تم تطبيق تحديث جديد."""
        try:
            local_json_path = os.path.join(self.game_dir, "game_data.json")
            if not os.path.isfile(local_json_path):
                return False

            with open(local_json_path, "r", encoding="utf-8") as f:
                local_data = json.load(f)
            if not isinstance(local_data, dict):
                return False

            website_url = str(local_data.get("website_url", "")).strip().rstrip("/")
            if not website_url:
                return False

            game_info_local = local_data.get("game_info") if isinstance(local_data.get("game_info"), dict) else {}
            local_version = str(game_info_local.get("version") or local_data.get("version") or "").strip()

            remote_json_url = f"{website_url}/game_data.json"
            remote_data = _fetch_json(remote_json_url, timeout=self.timeout)
            if not remote_data:
                return False

            game_info_remote = remote_data.get("game_info") if isinstance(remote_data.get("game_info"), dict) else {}
            remote_version = str(game_info_remote.get("version") or remote_data.get("version") or "").strip()

            if not _is_remote_newer(local_version, remote_version):
                return False

            entry = _select_download_entry(remote_data)
            if not entry:
                return False

            pkg_url = str(entry.get("url") or entry.get("file_name") or "").strip()
            if not pkg_url:
                return False
            if not pkg_url.startswith(("http://", "https://")):
                pkg_url = f"{website_url}/{pkg_url.lstrip('/')}"

            pkg_filename = str(entry.get("file_name") or os.path.basename(pkg_url.split("?", 1)[0]) or "update.tar.gz")
            self._emit("جاري التحديث في الخلفية...")

            with tempfile.TemporaryDirectory(prefix="oclock_update_") as tmp_dir:
                archive_path = os.path.join(tmp_dir, pkg_filename)
                _download_file(pkg_url, archive_path, timeout=max(self.timeout, 15.0))

                protected = {"saved_worlds.json", "game_data.json"}
                _safe_extract_archive(archive_path, self.game_dir, protected_names=protected)

            # تحديث game_data.json المحلي مع الإبقاء على saved_worlds.json محمياً
            updated_local = dict(local_data)
            for key, val in remote_data.items():
                if key != "saved_worlds":
                    updated_local[key] = val

            with open(local_json_path, "w", encoding="utf-8") as f:
                json.dump(updated_local, f, ensure_ascii=False, indent=2)

            if remote_version:
                self._emit(f"تم التحديث إلى الإصدار {remote_version} — سيُفعّل عند التشغيل القادم.")
            else:
                self._emit("تم التحديث إلى الإصدار الجديد — سيُفعّل عند التشغيل القادم.")
            return True

        except (urllib.error.URLError, TimeoutError, json.JSONDecodeError, OSError, tarfile.TarError, zipfile.BadZipFile):
            # تجاهل أخطاء الشبكة أو عدم توفر الإنترنت بصمت
            return False
        except Exception:
            return False