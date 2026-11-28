#!/usr/bin/env python3
"""
Compile the portable C99 6-state Agent LED animation library and export via ctypes:
  1. 9x9 integer-scaled preview GIFs (output/preview_9x9/)
  2. 2x3 6-in-1 comparison overview GIF (output/preview_9x9/agent_states_6in1_overview.gif)
  3. RM01 32x32 board-ready GIFs, <= 32 frames, >= 50 ms/frame (output/board_32x32/)
"""

import argparse
import ctypes
import platform
import subprocess
import sys
from pathlib import Path
from typing import List, Optional, Tuple

from PIL import Image, ImageDraw

ROOT_DIR = Path(__file__).resolve().parent.parent
C_SRC_DIR = ROOT_DIR / "c_src"
BUILD_DIR = ROOT_DIR / "build"
OUT_PREVIEW_DIR = ROOT_DIR / "output" / "preview_9x9"
OUT_BOARD_DIR = ROOT_DIR / "output" / "board_32x32"

C_SOURCES = [
    "anim_01_thinking.c",
    "anim_02_searching.c",
    "anim_03_translating.c",
    "anim_04_sorting.c",
    "anim_05_deploying.c",
    "anim_06_done.c",
    "agent_anim_registry.c",
]


class AgentRgb(ctypes.Structure):
    _fields_ = [("r", ctypes.c_uint8), ("g", ctypes.c_uint8), ("b", ctypes.c_uint8)]


class AgentAnimParams(ctypes.Structure):
    _fields_ = [("speed", ctypes.c_float), ("primary_color", AgentRgb), ("brightness", ctypes.c_float)]


class AgentAnimInfo(ctypes.Structure):
    _fields_ = [
        ("enum_id", ctypes.c_int),
        ("id", ctypes.c_char_p),
        ("name", ctypes.c_char_p),
        ("grid_row", ctypes.c_uint8),
        ("grid_col", ctypes.c_uint8),
        ("period_ms", ctypes.c_uint32),
        ("default_color", AgentRgb),
        ("render", ctypes.c_void_p),
    ]


def shared_lib_path() -> Path:
    s = platform.system()
    if s == "Darwin":
        return BUILD_DIR / "libagent_anim.dylib"
    if s == "Windows":
        return BUILD_DIR / "agent_anim.dll"
    return BUILD_DIR / "libagent_anim.so"


def compile_library(compiler: str = "cc") -> Path:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    lib_path = shared_lib_path()
    cmd = [
        compiler, "-std=c99", "-O2", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-fPIC",
        "-dynamiclib" if platform.system() == "Darwin" else "-shared",
        "-I", str(C_SRC_DIR),
        *[str(C_SRC_DIR / s) for s in C_SOURCES],
        "-o", str(lib_path), "-lm",
    ]
    print("[build]", " ".join(cmd))
    subprocess.run(cmd, check=True)
    return lib_path


def load_library(lib_path: Path) -> ctypes.CDLL:
    lib = ctypes.CDLL(str(lib_path))
    lib.agent_anim_count.argtypes = []
    lib.agent_anim_count.restype = ctypes.c_size_t
    lib.agent_anim_get_by_index.argtypes = [ctypes.c_size_t]
    lib.agent_anim_get_by_index.restype = ctypes.POINTER(AgentAnimInfo)
    lib.agent_anim_render_by_index.argtypes = [
        ctypes.c_size_t, ctypes.c_uint32, ctypes.POINTER(AgentAnimParams), ctypes.POINTER(ctypes.c_uint8)
    ]
    lib.agent_anim_render_by_index.restype = ctypes.c_int
    return lib


def render_9x9(lib: ctypes.CDLL, idx: int, elapsed_ms: int, params: Optional[AgentAnimParams] = None) -> bytes:
    buf = (ctypes.c_uint8 * 243)()
    p = ctypes.byref(params) if params is not None else None
    rc = lib.agent_anim_render_by_index(idx, int(elapsed_ms), p, buf)
    if rc != 0:
        raise RuntimeError(f"agent_anim_render_by_index failed: {rc}")
    return bytes(buf)


def upscale_9x9(rgb243: bytes, cell_size: int = 32, cell_gap: int = 2) -> Image.Image:
    dim = 9 * cell_size
    if cell_gap <= 0:
        return Image.frombytes("RGB", (9, 9), rgb243).resize((dim, dim), Image.Resampling.NEAREST)
    img = Image.new("RGB", (dim, dim), (0, 0, 0))
    draw = ImageDraw.Draw(img)
    pad_lo = cell_gap // 2
    pad_hi = cell_gap - pad_lo
    i = 0
    for y in range(9):
        y0 = y * cell_size + pad_lo
        y1 = (y + 1) * cell_size - pad_hi - 1
        for x in range(9):
            r, g, b = rgb243[i], rgb243[i + 1], rgb243[i + 2]
            i += 3
            if (r | g | b) != 0:
                x0 = x * cell_size + pad_lo
                x1 = (x + 1) * cell_size - pad_hi - 1
                draw.rectangle([x0, y0, x1, y1], fill=(r, g, b))
    return img


def render_board_32x32(rgb243: bytes, layout: str = "dot2x2") -> Image.Image:
    img = Image.new("RGB", (32, 32), (0, 0, 0))
    px = img.load()
    ox, oy, step, size = (2, 2, 3, 3) if layout == "solid3x3" else (3, 3, 3, 2)
    i = 0
    for y in range(9):
        by = oy + y * step
        for x in range(9):
            r, g, b = rgb243[i], rgb243[i + 1], rgb243[i + 2]
            i += 3
            if (r | g | b) != 0:
                bx = ox + x * step
                for dy in range(size):
                    for dx in range(size):
                        px[bx + dx, by + dy] = (r, g, b)
    return img


def choose_preview_timing(period_ms: int) -> Tuple[int, int]:
    for d in [40, 30, 50, 20, 60]:
        if period_ms % d == 0:
            return period_ms // d, d
    n = max(1, round(period_ms / 40.0))
    return n, max(20, round(period_ms / n / 10.0) * 10)


def choose_board_timing(period_ms: int, max_frames: int = 32, min_delay_ms: int = 50) -> Tuple[int, int]:
    for n in range(max_frames, 0, -1):
        if period_ms % (n * 10) == 0:
            delay = period_ms // n
            if delay >= min_delay_ms:
                return n, delay
    n = min(max_frames, max(1, period_ms // min_delay_ms))
    delay = max(min_delay_ms, int(round((period_ms / n) / 10.0)) * 10)
    return n, delay


def quantize_no_dither(frames_rgb: List[Image.Image]) -> List[Image.Image]:
    step = max(1, len(frames_rgb) // 16)
    samples = frames_rgb[::step][:16]
    sw, sh = samples[0].size
    mosaic = Image.new("RGB", (sw * len(samples), sh), (0, 0, 0))
    for i, im in enumerate(samples):
        mosaic.paste(im, (i * sw, 0))
    pal = mosaic.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = pal.getpalette()
    if not any(p[i * 3] == 0 and p[i * 3 + 1] == 0 and p[i * 3 + 2] == 0 for i in range(255)):
        p[255 * 3 : 255 * 3 + 3] = [0, 0, 0]
        pal.putpalette(p)
    return [im.quantize(palette=pal, dither=Image.Dither.NONE) for im in frames_rgb]


def save_gif(frames_rgb: List[Image.Image], out_path: Path, delay_ms: int) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    frames_p = quantize_no_dither(frames_rgb)
    frames_p[0].save(
        str(out_path), save_all=True, append_images=frames_p[1:],
        duration=delay_ms, loop=0, optimize=True, disposal=2,
    )


def export_overview(lib: ctypes.CDLL, infos: List[AgentAnimInfo], out_path: Path) -> Tuple[int, int]:
    cell_size, cell_gap = 18, 2
    mat_px = 9 * cell_size
    pad_x, pad_y, label_h, header_h = 26, 22, 20, 36
    card_w, card_h = mat_px + 20, mat_px + label_h + 16
    cols, rows = 2, 3
    total_w = pad_x + cols * card_w + (cols - 1) * pad_x + pad_x
    total_h = header_h + pad_y + rows * card_h + (rows - 1) * pad_y + pad_y

    # LCM(1000, 2000, 3000, 2400, 2000, 1500) = 12000 ms -> exact seamless loop for all 6!
    duration_ms, delay_ms = 12000, 60
    n_frames = duration_ms // delay_ms
    frames: List[Image.Image] = []

    for fi in range(n_frames):
        t_ms = fi * delay_ms
        canvas = Image.new("RGB", (total_w, total_h), (0, 0, 0))
        draw = ImageDraw.Draw(canvas)
        draw.text((pad_x, 12), "Thinking - Is Never Just Thinking (6 Agent States, 9x9)", fill=(180, 180, 180))

        for idx, info in enumerate(infos):
            r, c = int(info.grid_row), int(info.grid_col)
            x0 = pad_x + c * (card_w + pad_x)
            y0 = header_h + pad_y + r * (card_h + pad_y)
            draw.rectangle([x0, y0, x0 + card_w - 1, y0 + card_h - 1], fill=(0, 0, 0), outline=(32, 32, 32))
            rgb243 = render_9x9(lib, idx, t_ms)
            canvas.paste(upscale_9x9(rgb243, cell_size=cell_size, cell_gap=cell_gap), (x0 + 10, y0 + 8))
            aid = info.id.decode("utf-8")
            draw.text((x0 + 10, y0 + mat_px + 14), f"{idx + 1:02d} {aid} ({info.period_ms}ms)", fill=(140, 140, 140))

        frames.append(canvas)

    save_gif(frames, out_path, delay_ms)
    return n_frames, delay_ms


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile C 6-state Agent LED animations and export GIFs.")
    parser.add_argument("--cell-size", type=int, default=32)
    parser.add_argument("--cell-gap", type=int, default=2)
    parser.add_argument("--board-layout", choices=["dot2x2", "solid3x3"], default="dot2x2")
    parser.add_argument("--compiler", default="cc")
    args = parser.parse_args()

    lib = load_library(compile_library(args.compiler))
    count = int(lib.agent_anim_count())
    infos = [lib.agent_anim_get_by_index(i).contents for i in range(count)]

    print(f"\nExporting {count} agent state animations (preview cell={args.cell_size}px, board=32x32 {args.board_layout}):")
    for idx, info in enumerate(infos):
        aid = info.id.decode("utf-8")
        period_ms = int(info.period_ms)

        p_frames, p_delay = choose_preview_timing(period_ms)
        p_imgs = [upscale_9x9(render_9x9(lib, idx, fi * p_delay), args.cell_size, args.cell_gap) for fi in range(p_frames)]
        p_path = OUT_PREVIEW_DIR / f"{idx + 1:02d}_{aid}.gif"
        save_gif(p_imgs, p_path, p_delay)

        b_frames, b_delay = choose_board_timing(period_ms, max_frames=32, min_delay_ms=50)
        assert b_frames <= 32 and b_delay >= 50
        b_imgs = [
            render_board_32x32(render_9x9(lib, idx, int(round(fi * (period_ms / float(b_frames))))), args.board_layout)
            for fi in range(b_frames)
        ]
        b_path = OUT_BOARD_DIR / f"{idx + 1:02d}_{aid}_32x32.gif"
        save_gif(b_imgs, b_path, b_delay)

        print(
            f"  [{idx + 1:02d}] {aid:12s} period={period_ms:4d}ms | "
            f"preview: {p_frames:2d}f x {p_delay:2d}ms ({p_path.stat().st_size // 1024:3d}KB) | "
            f"32x32: {b_frames:2d}f x {b_delay:3d}ms ({b_path.stat().st_size:5d}B)"
        )

    ov_path = OUT_PREVIEW_DIR / "agent_states_6in1_overview.gif"
    ov_f, ov_d = export_overview(lib, infos, ov_path)
    print(f"\n  [6in1] {ov_path} : {ov_f}f x {ov_d}ms ({ov_path.stat().st_size // 1024}KB)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
