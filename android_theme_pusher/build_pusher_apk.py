#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Zero-Gradle builder for MiniDashThemePusher.apk bundling .ztheme packages from theme_studio."""
from __future__ import annotations

import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile

APP_DIR = Path(__file__).resolve().parent
MANIFEST = APP_DIR / "AndroidManifest.xml"
SRC_DIR = APP_DIR / "src"
DEFAULT_THEME_DIST = (
    (APP_DIR.parent / "theme_studio" / "dist")
    if (APP_DIR.parent / "theme_studio" / "dist").is_dir()
    else (APP_DIR.parent / "presets")
)
OUT_APK = APP_DIR / "out" / "MiniDashThemePusher.apk"
DEBUG_KEYSTORE = APP_DIR / "debug.keystore"


def _find_android_sdk() -> Path:
    candidates = []
    for k in ("ANDROID_HOME", "ANDROID_SDK_ROOT"):
        v = os.environ.get(k, "").strip()
        if v:
            candidates.append(Path(v))
    local_app = os.environ.get("LOCALAPPDATA", "").strip()
    candidates.extend([
        Path(r"D:\Program Files\Android\SDK"),
        Path(local_app) / "Android" / "Sdk" if local_app else Path(),
        Path(r"C:\Android\Sdk"),
        Path(r"D:\Android\Sdk"),
    ])
    for c in candidates:
        if c and c.is_dir() and (c / "platforms").is_dir() and (c / "build-tools").is_dir():
            return c
    raise FileNotFoundError("Android SDK not found")


def _find_jdk_bin() -> Path:
    candidates = []
    jh = os.environ.get("JAVA_HOME", "").strip()
    if jh:
        candidates.append(Path(jh) / "bin")
    javac_on_path = shutil.which("javac")
    if javac_on_path:
        candidates.append(Path(javac_on_path).resolve().parent)
    candidates.extend([
        Path(r"D:\Program Files\Huawei\DevEco Studio\jbr\bin"),
        Path(r"C:\Program Files\Android\Android Studio\jbr\bin"),
    ])
    for c in candidates:
        if (c / "javac.exe").is_file() and (c / "keytool.exe").is_file():
            return c
        if (c / "javac").is_file() and (c / "keytool").is_file():
            return c
    raise FileNotFoundError("JDK bin directory not found")


def _pick_latest_dir(parent: Path) -> Path:
    dirs = [p for p in parent.iterdir() if p.is_dir()]
    if not dirs:
        raise FileNotFoundError(f"No build-tools under {parent}")

    def ver_key(p: Path) -> tuple[int, ...]:
        nums = [int(x) if x.isdigit() else 0 for x in p.name.replace("-", ".").split(".")]
        return tuple(nums)

    dirs.sort(key=ver_key, reverse=True)
    return dirs[0]


def _pick_android_jar(sdk: Path) -> Path:
    platforms = sorted(
        [p for p in (sdk / "platforms").iterdir() if p.is_dir() and (p / "android.jar").is_file()],
        key=lambda p: p.name,
        reverse=True,
    )
    for pref in ("android-36", "android-35", "android-34", "android-33"):
        for p in platforms:
            if p.name == pref:
                return p / "android.jar"
    return platforms[0] / "android.jar"


def _run(cmd: list[str], env: dict[str, str]) -> None:
    print("[BUILD]", " ".join(str(x) for x in cmd))
    res = subprocess.run(cmd, env=env, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if res.stdout.strip():
        print(res.stdout.strip())
    if res.stderr.strip():
        print(res.stderr.strip(), file=sys.stderr)
    if res.returncode != 0:
        raise RuntimeError(f"Command failed ({res.returncode}): {cmd[0]}")


def build_apk(theme_dist: Path = DEFAULT_THEME_DIST, out_apk: Path = OUT_APK) -> Path:
    sdk = _find_android_sdk()
    jdk_bin = _find_jdk_bin()
    build_tools = _pick_latest_dir(sdk / "build-tools")
    android_jar = _pick_android_jar(sdk)

    ext = ".exe" if os.name == "nt" else ""
    aapt2 = build_tools / f"aapt2{ext}"
    d8 = build_tools / ("d8.bat" if os.name == "nt" else "d8")
    zipalign = build_tools / f"zipalign{ext}"
    apksigner = build_tools / ("apksigner.bat" if os.name == "nt" else "apksigner")
    javac = jdk_bin / f"javac{ext}"
    keytool = jdk_bin / f"keytool{ext}"

    env = os.environ.copy()
    env["JAVA_HOME"] = str(jdk_bin.parent)
    env["PATH"] = f"{jdk_bin}{os.pathsep}{env.get('PATH', '')}"

    build_dir = APP_DIR / "build"
    if build_dir.exists():
        shutil.rmtree(build_dir)
    classes_dir = build_dir / "classes"
    dex_dir = build_dir / "dex"
    assets_dir = build_dir / "assets"
    themes_assets = assets_dir / "themes"
    classes_dir.mkdir(parents=True)
    dex_dir.mkdir(parents=True)
    themes_assets.mkdir(parents=True)

    bundled_count = 0
    if theme_dist.is_dir():
        for zf in sorted(theme_dist.glob("*.ztheme")):
            shutil.copy2(zf, themes_assets / zf.name)
            bundled_count += 1
    print(f"[ASSETS] Bundled {bundled_count} .ztheme packages from {theme_dist}")

    unaligned = build_dir / "app-unaligned.apk"
    aligned = build_dir / "app-aligned.apk"

    _run([
        str(aapt2), "link",
        "-I", str(android_jar),
        "--manifest", str(MANIFEST),
        "-A", str(assets_dir),
        "--min-sdk-version", "29",
        "--target-sdk-version", "33",
        "-o", str(unaligned),
    ], env)

    java_files = [str(p) for p in sorted(SRC_DIR.rglob("*.java"))]
    _run([
        str(javac), "-encoding", "UTF-8", "-source", "8", "-target", "8", "-Xlint:-options",
        "-cp", str(android_jar), "-d", str(classes_dir), *java_files,
    ], env)

    class_files = [str(p) for p in sorted(classes_dir.rglob("*.class"))]
    _run([
        str(d8), "--min-api", "29", "--lib", str(android_jar), "--output", str(dex_dir), *class_files,
    ], env)

    with zipfile.ZipFile(unaligned, "a", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.write(dex_dir / "classes.dex", "classes.dex")

    _run([str(zipalign), "-p", "-f", "4", str(unaligned), str(aligned)], env)

    if not DEBUG_KEYSTORE.is_file():
        _run([
            str(keytool), "-genkeypair", "-v",
            "-keystore", str(DEBUG_KEYSTORE),
            "-storepass", "android",
            "-alias", "androiddebugkey",
            "-keypass", "android",
            "-keyalg", "RSA",
            "-keysize", "2048",
            "-validity", "10000",
            "-dname", "CN=Android Debug,O=Android,C=US",
        ], env)

    out_apk.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(aligned, out_apk)
    _run([
        str(apksigner), "sign",
        "--ks", str(DEBUG_KEYSTORE),
        "--ks-pass", "pass:android",
        "--ks-key-alias", "androiddebugkey",
        "--key-pass", "pass:android",
        str(out_apk),
    ], env)
    _run([str(apksigner), "verify", "--verbose", str(out_apk)], env)
    print(f"[OK] Built signed APK: {out_apk} ({out_apk.stat().st_size} bytes)")
    return out_apk


if __name__ == "__main__":
    build_apk()
