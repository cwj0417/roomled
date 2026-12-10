#!/usr/bin/env python3
"""把固件主题源码渲染成 PNG/GIF，用于开发时预览 128x64 面板效果。

用法示例：
  python3 tools/preview/preview.py                     # 当前时间渲染全部主题
  python3 tools/preview/preview.py --time 22:05 --theme 2
  python3 tools/preview/preview.py --time 07:30 --gif  # 额外输出动画 GIF
"""

import argparse
import datetime
import pathlib
import shutil
import subprocess
import sys

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent          # roomled/
LIB = ROOT / "lib" / "roomled-core"
OUT = HERE / "out"
BUILD = HERE / "build"

THEME_NAMES = {0: "clock", 1: "minecraft", 2: "cinnamoroll", 3: "pawpatrol",
               4: "countdown", 5: "timeup", 6: "bare", 7: "game2048",
               8: "game2048_end", 9: "tank", 10: "tank_wait", 11: "shuffle"}


def build() -> pathlib.Path:
    exe = BUILD / "preview"
    sources = [HERE / "main.cpp", HERE / "gfx_stub.h", HERE / "font5x7.h"]
    lib_sources = list((LIB / "themes").glob("*.h")) + \
        list((LIB / "games").glob("*.h")) + [LIB / "Portrait.h"]
    if exe.exists() and all(exe.stat().st_mtime >= p.stat().st_mtime
                            for p in sources + lib_sources):
        return exe

    compiler = shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        sys.exit("找不到 g++ / clang++，请先安装 Xcode Command Line Tools")
    BUILD.mkdir(parents=True, exist_ok=True)
    cmd = [
        compiler, "-std=c++11", "-O2", "-Wall", "-Wextra",
        f"-I{HERE}", f"-I{HERE / 'shim'}", f"-I{LIB}", f"-I{LIB / 'themes'}",
        str(HERE / "main.cpp"), "-o", str(exe),
    ]
    subprocess.run(cmd, check=True)
    return exe


def render(exe: pathlib.Path, theme: int, hour: int, minute: int,
           use24h: bool, synced: bool, now_ms: int, path: pathlib.Path) -> None:
    subprocess.run([
        str(exe), str(theme), str(hour), str(minute),
        "1" if use24h else "0", "1" if synced else "0",
        str(now_ms), str(path),
    ], check=True)


def to_png(ppm: pathlib.Path, png: pathlib.Path, scale: int) -> None:
    img = Image.open(ppm).convert("RGB")
    img.resize((img.width * scale, img.height * scale), Image.NEAREST).save(png)


def make_gif(exe: pathlib.Path, theme: int, hour: int, minute: int,
             use24h: bool, frames: int, step_ms: int, duration: int,
             scale: int, gif: pathlib.Path) -> None:
    tmp = BUILD / f"gif_theme{theme}"
    tmp.mkdir(parents=True, exist_ok=True)
    images = []
    for i in range(frames):
        ppm = tmp / f"f{i:03d}.ppm"
        render(exe, theme, hour, minute, use24h, True, i * step_ms, ppm)
        img = Image.open(ppm).convert("RGB")
        images.append(img.resize((img.width * scale, img.height * scale),
                                 Image.NEAREST))
        ppm.unlink()
    images[0].save(gif, save_all=True, append_images=images[1:],
                   duration=duration, loop=0, optimize=False)


def parse_time(text: str) -> tuple[int, int]:
    parts = text.split(":")
    if len(parts) != 2:
        raise argparse.ArgumentTypeError("时间格式应为 HH:MM")
    hour, minute = int(parts[0]), int(parts[1])
    if not (0 <= hour <= 23 and 0 <= minute <= 59):
        raise argparse.ArgumentTypeError("时间超出范围")
    return hour, minute


def main() -> None:
    parser = argparse.ArgumentParser(description="RoomLED 主题预览")
    default_time = datetime.datetime.now().strftime("%H:%M")
    parser.add_argument("--time", type=parse_time, default=parse_time(default_time),
                        help="显示时间 HH:MM（默认当前时间）")
    parser.add_argument("--theme", default="all",
                        help="主题编号 0/1/2 或 all（默认 all）")
    parser.add_argument("--gif", action="store_true", help="额外输出动画 GIF")
    parser.add_argument("--scale", type=int, default=6, help="放大倍数（默认 6）")
    parser.add_argument("--no24h", action="store_true", help="使用 12 小时制")
    args = parser.parse_args()

    hour, minute = args.time
    use24h = not args.no24h
    themes = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11] if args.theme == "all" else [int(args.theme)]
    OUT.mkdir(parents=True, exist_ok=True)

    exe = build()
    for theme in themes:
        name = THEME_NAMES.get(theme, f"theme{theme}")
        ppm = OUT / f"{name}_{hour:02d}{minute:02d}.ppm"
        png = ppm.with_suffix(".png")
        render(exe, theme, hour, minute, use24h, True, 1000, ppm)
        to_png(ppm, png, args.scale)
        ppm.unlink()
        print(png)

    if args.gif:
        for theme, frames, step, duration in ((2, 36, 120, 120), (1, 30, 200, 200),
                                              (3, 36, 120, 120)):
            gif = OUT / f"{THEME_NAMES[theme]}_anim.gif"
            make_gif(exe, theme, hour, minute, use24h, frames, step, duration,
                     max(3, args.scale // 2), gif)
            print(gif)


if __name__ == "__main__":
    main()
