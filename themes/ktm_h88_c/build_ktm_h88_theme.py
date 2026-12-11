#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
Build, verify, sign, and package KTM H88 (com.zeewho.style.ktm-h88) native C99 theme (layout.so).

Outputs in themes/ktm_h88_c/dist/:
  - layout.so                    (ARMv7hf Cortex-A7 hardfp stripped shared library, GLIBC<=2.30, 0 heap)
  - layout.so.sig                (64-byte RFC 8032 Ed25519 signature)
  - ktm_h88_signed.ztheme        (H88 公路线性主表 signed .ztheme package)
  - ktm_h88_rcr_signed.ztheme    (KTM 990 RC R 赛道对称双翼 signed .ztheme package)
  - ktm_h88_moto_signed.ztheme   (KTM H88 · KTM 街车版 signed .ztheme package)
  - ktm_h88_unsigned.ztheme      (Unsigned developer-mode .ztheme package)
And host test DLL in build/ktm_h88/layout_ktm_h88_host.dll (on Windows) or .so (on Linux),
also mirrored to ../MIniddashProject_AE5/build/host_sim/ktm_h88_plugin.{dll,so} when present.
"""
from __future__ import annotations

import hashlib
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

THEME_DIR = Path(__file__).resolve().parent
STUDIO_ROOT = THEME_DIR.parents[1]
WORKSPACE_ROOT = STUDIO_ROOT.parent
IS_WIN = platform.system() == "Windows"
EXE_EXT = ".exe" if IS_WIN else ""

SRC_C = THEME_DIR / "theme_ktm_h88.c"
CHARSET_TXT = THEME_DIR / "charset_zh.txt"
BASE_THEME_JSON = THEME_DIR / "theme.json"
PREVIEW_PNG = THEME_DIR / "preview.png"
ASSETS_DIR = THEME_DIR / "assets"
DIST_DIR = THEME_DIR / "dist"
HOST_BUILD_DIR = STUDIO_ROOT / "build" / "ktm_h88"

SCENE_ASSETS = [
    "scene_sport.png",
    "scene_street.png",
    "scene_eco.png",
]
AE5_ASSETS = SCENE_ASSETS + [
    "ae5_hero.png",
    "ae5_rider.png",
]
KTM_MOTO_ASSETS = SCENE_ASSETS + [
    "moto_hero.png",
    "rider_pass.png",
]

# Default RFC 8032 Vector 1 seed matching plugin_host.cpp kDefaultOfficialPubKey
# (d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a)
DEFAULT_SIGN_SEED_HEX = "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60"
EXPECTED_PUBKEY_HEX = "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a"


# ---------------- Self-Contained Pure-Python RFC 8032 Ed25519 ----------------

_B = 256
_Q = 2**255 - 19
_L = 2**252 + 27742317777372353535851937790883648493


def _inv(x: int) -> int:
    return pow(x, _Q - 2, _Q)


_D = (-121665 * _inv(121666)) % _Q
_I = pow(2, (_Q - 1) // 4, _Q)


def _xrecover(y: int) -> int:
    xx = (y * y - 1) * _inv(_D * y * y + 1)
    x = pow(xx, (_Q + 3) // 8, _Q)
    if (x * x - xx) % _Q != 0:
        x = (x * _I) % _Q
    if x % 2 != 0:
        x = _Q - x
    return x


_BY = (4 * _inv(5)) % _Q
_BX = _xrecover(_BY)
_BASE = (_BX % _Q, _BY % _Q, 1, (_BX * _BY) % _Q)


def _edwards_add(P, Q):
    x1, y1, z1, t1 = P
    x2, y2, z2, t2 = Q
    a = ((y1 - x1) * (y2 - x2)) % _Q
    b = ((y1 + x1) * (y2 + x2)) % _Q
    c = (t1 * 2 * _D * t2) % _Q
    dd = (z1 * 2 * z2) % _Q
    e = b - a
    f = dd - c
    g = dd + c
    h = b + a
    return (e * f) % _Q, (g * h) % _Q, (f * g) % _Q, (e * h) % _Q


def _scalarmult(P, e: int):
    R = (0, 1, 1, 0)
    Q = P
    while e > 0:
        if e & 1:
            R = _edwards_add(R, Q)
        Q = _edwards_add(Q, Q)
        e >>= 1
    return R


def _encodepoint(P) -> bytes:
    x, y, z, _ = P
    zi = _inv(z)
    x = (x * zi) % _Q
    y = (y * zi) % _Q
    bits = y | ((x & 1) << 255)
    return bits.to_bytes(32, "little")


def ed25519_pubkey(seed32: bytes) -> bytes:
    assert len(seed32) == 32
    h = hashlib.sha512(seed32).digest()
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    return _encodepoint(_scalarmult(_BASE, a))


def ed25519_sign(seed32: bytes, msg: bytes) -> bytes:
    assert len(seed32) == 32
    h = hashlib.sha512(seed32).digest()
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    prefix = h[32:]
    A = _encodepoint(_scalarmult(_BASE, a))
    r = int.from_bytes(hashlib.sha512(prefix + msg).digest(), "little") % _L
    R = _encodepoint(_scalarmult(_BASE, r))
    k = int.from_bytes(hashlib.sha512(R + A + msg).digest(), "little") % _L
    S = (r + k * a) % _L
    return R + S.to_bytes(32, "little")


# ---------------- Toolchain & Gate Helpers ----------------

def find_host_gcc() -> Path:
    candidates = [
        Path(r"D:\mingw64\bin\gcc.exe"),
        Path(shutil.which("gcc") or ""),
    ]
    for c in candidates:
        if c.is_file():
            return c
    raise FileNotFoundError("Host gcc not found")


def find_arm_toolchain_prefix() -> Path:
    env_tc = os.environ.get("ARM_TC_BIN")
    candidates = []
    if env_tc:
        candidates.append(Path(env_tc))
    candidates.extend([
        WORKSPACE_ROOT / "toolchain" / ("arm-gnu-9.2" if IS_WIN else "arm-gnu-9.2-linux") / "bin",
        WORKSPACE_ROOT / "toolchain" / "arm-gnu-9.2" / "bin",
        STUDIO_ROOT / "toolchain" / ("arm-gnu-9.2" if IS_WIN else "arm-gnu-9.2-linux") / "bin",
    ])
    which_arm = shutil.which(f"arm-none-linux-gnueabihf-gcc{EXE_EXT}")
    if which_arm:
        candidates.append(Path(which_arm).parent)
    for d in candidates:
        gcc = d / f"arm-none-linux-gnueabihf-gcc{EXE_EXT}"
        if gcc.is_file():
            return d / "arm-none-linux-gnueabihf"
    raise FileNotFoundError("arm-none-linux-gnueabihf-gcc not found under toolchain/arm-gnu-9.2/bin")


def run_cmd(cmd: list[str]) -> str:
    res = subprocess.run(cmd, text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
    if res.returncode != 0:
        print(res.stdout)
        raise RuntimeError(f"Command failed ({res.returncode}): {' '.join(cmd)}")
    return res.stdout


def sync_charset() -> None:
    src = SRC_C.read_text(encoding="utf-8")
    no_comments = re.sub(r"/\*.*?\*/|//[^\n]*", "", src, flags=re.S)
    strings = re.findall(r'"((?:\\.|[^"\\])*)"', no_comments)
    cjk = "".join(sorted({ch for s in strings for ch in s if "\u4e00" <= ch <= "\u9fff"}))
    CHARSET_TXT.write_text(cjk + "\n", encoding="utf-8", newline="\n")
    print(f"[CHARSET] Synced {CHARSET_TXT.name} ({len(cjk)} CJK chars: {cjk})")


def build_host_lib() -> Path:
    HOST_BUILD_DIR.mkdir(parents=True, exist_ok=True)
    gcc = find_host_gcc()
    ext = ".dll" if IS_WIN else ".so"
    out = HOST_BUILD_DIR / f"layout_ktm_h88_host{ext}"
    cmd = [
        str(gcc),
        "-std=c99", "-Os", "-fvisibility=hidden", "-shared",
        "-Wall", "-Wextra", "-Werror",
        f"-I{THEME_DIR}",
        str(SRC_C), "-lm", "-o", str(out),
    ]
    if not IS_WIN:
        cmd.insert(3, "-fPIC")
    run_cmd(cmd)
    print(f"[HOST CC] Built {out.relative_to(STUDIO_ROOT)} ({out.stat().st_size:,} B, 0 warnings)")
    host_sim_env = os.environ.get("MINIDASH_HOST_SIM_DIR")
    host_sim_dir = (
        Path(host_sim_env)
        if host_sim_env
        else (WORKSPACE_ROOT / "MIniddashProject_AE5" / "build" / "host_sim")
    )
    if host_sim_dir.is_dir():
        shutil.copy2(out, host_sim_dir / f"ktm_h88_plugin{ext}")
    return out


def build_and_audit_armhf_so() -> Path:
    DIST_DIR.mkdir(parents=True, exist_ok=True)
    tc_prefix = find_arm_toolchain_prefix()
    arm_gcc = Path(f"{tc_prefix}-gcc{EXE_EXT}")
    arm_strip = Path(f"{tc_prefix}-strip{EXE_EXT}")
    arm_nm = Path(f"{tc_prefix}-nm{EXE_EXT}")
    arm_readelf = Path(f"{tc_prefix}-readelf{EXE_EXT}")

    out_so = DIST_DIR / "layout.so"
    run_cmd([
        str(arm_gcc),
        "-mcpu=cortex-a7", "-mthumb", "-mfpu=neon", "-mfloat-abi=hard",
        "-std=c99", "-Os", "-fPIC", "-fvisibility=hidden", "-shared",
        "-Wall", "-Wextra", "-Werror",
        f"-I{THEME_DIR}",
        str(SRC_C), "-lm", "-o", str(out_so),
    ])
    run_cmd([str(arm_strip), "--strip-unneeded", str(out_so)])

    so_size = out_so.stat().st_size
    if so_size > 96 * 1024:
        raise RuntimeError(f"layout.so size {so_size} exceeds 96 KiB P0 NVM mirror budget")

    # Gate 1: ELF header flags & machine
    hdr = run_cmd([str(arm_readelf), "-h", str(out_so)])
    if "0x5000400" not in hdr.lower():
        raise RuntimeError(f"ELF Flags not 0x5000400:\n{hdr}")

    # Gate 2: Dynamic dependencies
    dyn = run_cmd([str(arm_readelf), "-d", str(out_so)])
    needed = re.findall(r"\(NEEDED\)\s+Shared library:\s+\[([^\]]+)\]", dyn)
    allowed_libs = {"libc.so.6", "libm.so.6", "libgcc_s.so.1", "ld-linux-armhf.so.3"}
    bad_libs = [x for x in needed if x not in allowed_libs]
    if bad_libs:
        raise RuntimeError(f"Disallowed DT_NEEDED libraries: {bad_libs}")

    # Gate 3: Exported entry & zero heap/exec symbols
    nm_def = run_cmd([str(arm_nm), "-D", "--defined-only", str(out_so)])
    if "minidash_theme_entry" not in nm_def:
        raise RuntimeError(f"Missing minidash_theme_entry export:\n{nm_def}")
    nm_undef = run_cmd([str(arm_nm), "-D", "-u", str(out_so)])
    banned = {"malloc", "calloc", "realloc", "free", "aligned_alloc", "posix_memalign",
              "dlopen", "dlsym", "fork", "vfork", "system", "popen", "execve", "execl"}
    hit_ban = [b for b in banned if re.search(rf"\b{b}\b", nm_undef)]
    if hit_ban:
        raise RuntimeError(f"Forbidden dynamic symbol(s) detected: {hit_ban}\n{nm_undef}")

    # Gate 4: GLIBC <= 2.30 ceiling
    ver_out = run_cmd([str(arm_readelf), "-V", str(out_so)])
    vers = sorted(set(re.findall(r"GLIBC_(\d+)\.(\d+)", ver_out)), key=lambda x: (int(x[0]), int(x[1])))
    bad_vers = [f"GLIBC_{a}.{b}" for a, b in vers if (int(a), int(b)) > (2, 30)]
    if bad_vers:
        raise RuntimeError(f"Exceeds SPHE8368-U GLIBC <= 2.30 ceiling: {bad_vers}")
    max_glibc = f"GLIBC_{vers[-1][0]}.{vers[-1][1]}" if vers else "none"

    print(f"[ARMHF SO] {out_so.relative_to(STUDIO_ROOT)} ({so_size:,} B <= 96 KiB NVM limit)")
    print(f"  Flags: 0x5000400 | DT_NEEDED: {needed} | Max symbol ver: {max_glibc} | Heap syms: 0")
    return out_so


def write_ztheme(zip_path: Path, theme_obj: dict, so_bytes: bytes, sig_bytes: bytes | None,
                 asset_names: list[str] | None = None) -> None:
    if PREVIEW_PNG.is_file() and PREVIEW_PNG.stat().st_size > 256 * 1024:
        from PIL import Image
        with Image.open(PREVIEW_PNG) as im:
            im.convert("RGB").save(PREVIEW_PNG, format="PNG", optimize=True)
    json_bytes = (json.dumps(theme_obj, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        zf.writestr("theme.json", json_bytes)
        zf.writestr("layout.so", so_bytes)
        if sig_bytes is not None:
            zf.writestr("layout.so.sig", sig_bytes)
        if PREVIEW_PNG.is_file():
            zf.write(PREVIEW_PNG, "preview.png")
        for anm in (asset_names or []):
            ap = ASSETS_DIR / anm
            if ap.is_file():
                zf.write(ap, f"assets/{anm}")
    print(f"[PACKAGE] {zip_path.relative_to(STUDIO_ROOT)} ({zip_path.stat().st_size:,} B, {len(asset_names or [])} assets)")


def main() -> int:
    sync_charset()
    build_host_lib()
    so_path = build_and_audit_armhf_so()
    so_bytes = so_path.read_bytes()

    seed = bytes.fromhex(os.environ.get("MINIDASH_PLUGIN_SIGN_SEED", DEFAULT_SIGN_SEED_HEX))
    pub = ed25519_pubkey(seed)
    if seed == bytes.fromhex(DEFAULT_SIGN_SEED_HEX):
        assert pub.hex() == EXPECTED_PUBKEY_HEX, "Ed25519 self-check failed"
    sig64 = ed25519_sign(seed, so_bytes)
    sig_path = DIST_DIR / "layout.so.sig"
    sig_path.write_bytes(sig64)
    print(f"[ED25519] Signed layout.so -> {sig_path.name} (pub={pub.hex()[:16]}... sig={sig64.hex()[:16]}...)")

    base_cfg = json.loads(BASE_THEME_JSON.read_text(encoding="utf-8"))

    # 1. Default H88 Street Linear Cockpit — ZEEHO AE5 (signed, 5 VFX assets)
    write_ztheme(DIST_DIR / "ktm_h88_signed.ztheme", base_cfg, so_bytes, sig64, AE5_ASSETS)

    # 2. KTM 990 RC R Symmetric Twin-Wing Track Cockpit (signed, 5 KTM Moto VFX assets)
    rcr_cfg = dict(base_cfg)
    rcr_cfg["id"] = "ktm_h88_rcr"
    rcr_cfg["name"] = "KTM 990 RC R · 对称双翼"
    rcr_cfg["callsign"] = "KTM 990 RC R [RCR] [KTM]"
    write_ztheme(DIST_DIR / "ktm_h88_rcr_signed.ztheme", rcr_cfg, so_bytes, sig64, KTM_MOTO_ASSETS)

    # 3. KTM H88 Street Linear Cockpit — KTM Street Moto VFX variant (signed, 5 KTM Moto VFX assets)
    moto_cfg = dict(base_cfg)
    moto_cfg["id"] = "ktm_h88_moto"
    moto_cfg["name"] = "KTM H88 · KTM 街车版"
    moto_cfg["callsign"] = "KTM DUKE [KTM]"
    write_ztheme(DIST_DIR / "ktm_h88_moto_signed.ztheme", moto_cfg, so_bytes, sig64, KTM_MOTO_ASSETS)

    # 4. Unsigned developer-mode package (5 AE5 VFX assets)
    write_ztheme(DIST_DIR / "ktm_h88_unsigned.ztheme", base_cfg, so_bytes, None, AE5_ASSETS)
    return 0


if __name__ == "__main__":
    sys.exit(main())
