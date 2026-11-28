#!/usr/bin/env python3
"""
Compile the portable C99 LED animation library into a shared library and export:
  1. High-resolution integer-scaled 9x9 preview GIFs (output/preview_9x9/)
  2. 2x4 8-in-1 comparison overview GIF (output/preview_9x9/thinking_8in1_overview.gif)
  3. RM01 32x32 board-ready GIFs, <= 32 frames, >= 50 ms/frame (output/board_32x32/)

All frames are rendered strictly by invoking the compiled C library via ctypes.
"""

import argparse
import ctypes
import os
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
    "anim_01_ember_sparks.c",
    "anim_02_radial_breathe.c",
    "anim_03_orbit_bloom.c",
    "anim_04_halo_pendulum.c",
    "anim_05_inward_spiral.c",
    "anim_06_heartbeat_ecg.c",
    "anim_07_ribbon_loop.c",
    "anim_08_glider_life.c",
    "led_anim_registry.c",
]


class LedRgb(ctypes.Structure):
    _fields_ = [
        ("r", ctypes.c_uint8),
        ("g", ctypes.c_uint8),
        ("b", ctypes.c_uint8),
    ]


class LedAnimParams(ctypes.Structure):
    _fields_ = [
        ("speed", ctypes.c_float),
        ("primary_color", LedRgb),
        ("brightness", ctypes.c_float),
    ]


class LedAnimInfo(ctypes.Structure):
    _fields_ = [
        ("enum_id", ctypes.c_int),
        ("id", ctypes.c_char_p),
        ("name", ctypes.c_char_p),
        ("grid_row", ctypes.c_uint8),
        ("grid_col", ctypes.c_uint8),
        ("period_ms", ctypes.c_uint32),
        ("default_color", LedRgb),
        ("render", ctypes.c_void_p),
    ]


def shared_lib_path() -> Path:
    sys_name = platform.system()
    if sys_name == "Darwin":
        return BUILD_DIR / "libled_anim.dylib"
    if sys_name == "Windows":
        return BUILD_DIR / "led_anim.dll"
    return BUILD_DIR / "libled_anim.so"


def compile_library(compiler: str = "cc") -> Path:
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    lib_path = shared_lib_path()
    src_paths = [str(C_SRC_DIR / s) for s in C_SOURCES]

    cmd = [
        compiler,
        "-std=c99",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Wpedantic",
        "-Werror",
        "-fPIC",
    ]
    if platform.system() == "Darwin":
        cmd.append("-dynamiclib")
    else:
        cmd.append("-shared")

    cmd.extend(["-I", str(C_SRC_DIR)])
    cmd.extend(src_paths)
    cmd.extend(["-o", str(lib_path), "-lm"])

    print("[build]", " ".join(cmd))
    subprocess.run(cmd, check=True)
    print(f"[build] Compiled shared library -> {lib_path}")
    return lib_path


def load_library(lib_path: Path) -> ctypes.CDLL:
    lib = ctypes.CDLL(str(lib_path))

    lib.led_anim_count.argtypes = []
    lib.led_anim_count.restype = ctypes.c_size_t

    lib.led_anim_get_by_index.argtypes = [ctypes.c_size_t]
    lib.led_anim_get_by_index.restype = ctypes.POINTER(LedAnimInfo)

    lib.led_anim_render_by_index.argtypes = [
        ctypes.c_size_t,
        ctypes.c_uint32,
        ctypes.POINTER(LedAnimParams),
        ctypes.POINTER(ctypes.c_uint8),
    ]
    lib.led_anim_render_by_index.restype = ctypes.c_int
    return lib


def render_9x9_frame(
    lib: ctypes.CDLL,
    index: int,
    elapsed_ms: int,
    params: Optional[LedAnimParams] = None,
) -> bytes:
    buf = (ctypes.c_uint8 * 243)()
    p_ptr = ctypes.byref(params) if params is not None else None
    rc = lib.led_anim_render_by_index(index, int(elapsed_ms), p_ptr, buf)
    if rc != 0:
        raise RuntimeError(f"led_anim_render_by_index({index}, {elapsed_ms}) failed: {rc}")
    return bytes(buf)


def upscale_9x9_preview(rgb243: bytes, cell_size: int = 32, cell_gap: int = 2) -> Image.Image:
    """Render 9x9 RGB buffer onto (9*cell_size)x(9*cell_size) pure-black canvas."""
    dim = 9 * cell_size
    if cell_gap <= 0:
        img9 = Image.frombytes("RGB", (9, 9), rgb243)
        return img9.resize((dim, dim), Image.Resampling.NEAREST)

    img = Image.new("RGB", (dim, dim), (0, 0, 0))
    draw = ImageDraw.Draw(img)
    pad_lo = cell_gap // 2
    pad_hi = cell_gap - pad_lo
    idx = 0
    for y in range(9):
        y0 = y * cell_size + pad_lo
        y1 = (y + 1) * cell_size - pad_hi - 1
        for x in range(9):
            r, g, b = rgb243[idx], rgb243[idx + 1], rgb243[idx + 2]
            idx += 3
            if (r | g | b) != 0:
                x0 = x * cell_size + pad_lo
                x1 = (x + 1) * cell_size - pad_hi - 1
                draw.rectangle([x0, y0, x1, y1], fill=(r, g, b))
    return img


def render_board_32x32(rgb243: bytes, layout: str = "dot2x2") -> Image.Image:
    """Map 9x9 RGB frame onto an exact 32x32 pure-black LED board frame.
    - dot2x2:   each cell is 2x2 LEDs with 1px black pitch -> 26x26 centered with exact 3px border on all 4 sides.
    - solid3x3: each cell is 3x3 LEDs contiguous -> 27x27 centered (2px left/top, 3px right/bottom).
    """
    img = Image.new("RGB", (32, 32), (0, 0, 0))
    px = img.load()
    idx = 0
    if layout == "solid3x3":
        ox, oy, step, size = 2, 2, 3, 3
    else:
        ox, oy, step, size = 3, 3, 3, 2

    for y in range(9):
        by = oy + y * step
        for x in range(9):
            r, g, b = rgb243[idx], rgb243[idx + 1], rgb243[idx + 2]
            idx += 3
            if (r | g | b) != 0:
                bx = ox + x * step
                for dy in range(size):
                    for dx in range(size):
                        px[bx + dx, by + dy] = (r, g, b)
    return img


def choose_preview_timing(period_ms: int) -> Tuple[int, int]:
    """Choose (frame_count, delay_ms) where frame_count * delay_ms == period_ms."""
    preferred_delays = [40, 30, 50, 20, 60]
    if period_ms >= 8000:
        preferred_delays = [50, 60, 40, 80, 100]
    for d in preferred_delays:
        if period_ms % d == 0:
            return period_ms // d, d
    # Fallback: closest 10ms step near 40ms
    n = max(1, round(period_ms / 40.0))
    return n, max(20, round(period_ms / n / 10.0) * 10)


def choose_board_timing(period_ms: int, max_frames: int = 32, min_delay_ms: int = 50) -> Tuple[int, int]:
    """Choose largest frame_count <= max_frames with uniform 10ms-multiple delay >= min_delay_ms
    such that frame_count * delay_ms == period_ms."""
    for n in range(max_frames, 0, -1):
        if period_ms % (n * 10) == 0:
            delay = period_ms // n
            if delay >= min_delay_ms:
                return n, delay
    # Fallback if a custom period isn't evenly divisible: enforce strict constraints
    n = min(max_frames, max(1, period_ms // min_delay_ms))
    delay = max(min_delay_ms, int(round((period_ms / n) / 10.0)) * 10)
    return n, delay


def quantize_no_dither(frames_rgb: List[Image.Image]) -> List[Image.Image]:
    """Quantize frames using a shared adaptive palette with zero dithering and pure black preserved."""
    # Build a small mosaic of up to 16 evenly spaced frames to derive a unified 256-color palette
    step = max(1, len(frames_rgb) // 16)
    samples = frames_rgb[::step][:16]
    sw, sh = samples[0].size
    mosaic = Image.new("RGB", (sw * len(samples), sh), (0, 0, 0))
    for i, im in enumerate(samples):
        mosaic.paste(im, (i * sw, 0))
    pal_img = mosaic.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)

    # Ensure pure black (0, 0, 0) is explicitly in the palette
    palette = pal_img.getpalette()
    has_black = any(
        palette[i * 3] == 0 and palette[i * 3 + 1] == 0 and palette[i * 3 + 2] == 0
        for i in range(255)
    )
    if not has_black:
        palette[255 * 3 : 255 * 3 + 3] = [0, 0, 0]
        pal_img.putpalette(palette)

    out = [im.quantize(palette=pal_img, dither=Image.Dither.NONE) for im in frames_rgb]
    return out


def save_gif(frames_rgb: List[Image.Image], out_path: Path, delay_ms: int, optimize: bool = True) -> None:
    out_path.parent.mkdir(parents=True, exist_ok=True)
    frames_p = quantize_no_dither(frames_rgb)
    frames_p[0].save(
        str(out_path),
        save_all=True,
        append_images=frames_p[1:],
        duration=delay_ms,
        loop=0,
        optimize=optimize,
        disposal=2,
    )


def export_overview_gif(
    lib: ctypes.CDLL,
    infos: List[LedAnimInfo],
    out_path: Path,
    cell_size: int = 18,
    cell_gap: int = 2,
    duration_ms: int = 12000,
    delay_ms: int = 60,
) -> Tuple[int, int]:
    """Export 2 columns x 4 rows comparison overview GIF on pure black background."""
    mat_px = 9 * cell_size  # 162x162
    pad_x = 26
    pad_y = 22
    label_h = 20
    header_h = 36
    card_w = mat_px + 20
    card_h = mat_px + label_h + 16

    cols, rows = 2, 4
    total_w = pad_x + cols * card_w + (cols - 1) * pad_x + pad_x
    total_h = header_h + pad_y + rows * card_h + (rows - 1) * pad_y + pad_y

    n_frames = duration_ms // delay_ms
    frames: List[Image.Image] = []

    for fi in range(n_frames):
        t_ms = fi * delay_ms
        canvas = Image.new("RGB", (total_w, total_h), (0, 0, 0))
        draw = ImageDraw.Draw(canvas)
        draw.text((pad_x, 12), "Thinking - 8 Ways to Say It (9x9 LED Matrix)", fill=(180, 180, 180))

        for idx, info in enumerate(infos):
            r = int(info.grid_row)
            c = int(info.grid_col)
            x0 = pad_x + c * (card_w + pad_x)
            y0 = header_h + pad_y + r * (card_h + pad_y)

            # Subtle dark border to frame each 9x9 matrix without altering black LED off-state
            draw.rectangle(
                [x0, y0, x0 + card_w - 1, y0 + card_h - 1],
                fill=(0, 0, 0),
                outline=(32, 32, 32),
            )

            rgb243 = render_9x9_frame(lib, idx, t_ms, None)
            mat_img = upscale_9x9_preview(rgb243, cell_size=cell_size, cell_gap=cell_gap)
            canvas.paste(mat_img, (x0 + 10, y0 + 8))

            anim_id = info.id.decode("utf-8")
            label = f"{idx + 1:02d} {anim_id} ({info.period_ms}ms)"
            draw.text((x0 + 10, y0 + mat_px + 14), label, fill=(140, 140, 140))

        frames.append(canvas)

    save_gif(frames, out_path, delay_ms)
    return n_frames, delay_ms


def main() -> int:
    parser = argparse.ArgumentParser(description="Compile C LED animations and export preview + 32x32 board GIFs.")
    parser.add_argument("--cell-size", type=int, default=32, help="Preview pixel scale per 9x9 cell (default: 32 -> 288x288)")
    parser.add_argument("--cell-gap", type=int, default=2, help="Black pixel gap between preview cells (0 for solid blocks, default: 2)")
    parser.add_argument("--board-layout", choices=["dot2x2", "solid3x3"], default="dot2x2", help="9x9-to-32x32 board mapping (default: dot2x2)")
    parser.add_argument("--compiler", default="cc", help="C compiler command (default: cc)")
    args = parser.parse_args()

    lib_path = compile_library(args.compiler)
    lib = load_library(lib_path)

    count = int(lib.led_anim_count())
    infos = [lib.led_anim_get_by_index(i).contents for i in range(count)]

    print(f"\nExporting {count} animations (preview cell={args.cell_size}px, board=32x32 {args.board_layout}):")
    for idx, info in enumerate(infos):
        anim_id = info.id.decode("utf-8")
        period_ms = int(info.period_ms)

        # 1) Full-resolution 9x9 preview GIF
        p_frames, p_delay = choose_preview_timing(period_ms)
        preview_imgs = []
        for fi in range(p_frames):
            rgb243 = render_9x9_frame(lib, idx, fi * p_delay, None)
            preview_imgs.append(upscale_9x9_preview(rgb243, cell_size=args.cell_size, cell_gap=args.cell_gap))
        preview_path = OUT_PREVIEW_DIR / f"{idx + 1:02d}_{anim_id}.gif"
        save_gif(preview_imgs, preview_path, p_delay)

        # 2) RM01 32x32 board-ready GIF (<= 32 frames, >= 50 ms/frame)
        b_frames, b_delay = choose_board_timing(period_ms, max_frames=32, min_delay_ms=50)
        assert b_frames <= 32, f"Board frame count {b_frames} exceeds 32"
        assert b_delay >= 50, f"Board delay {b_delay}ms < 50ms"
        board_imgs = []
        for fi in range(b_frames):
            t_ms = int(round(fi * (period_ms / float(b_frames))))
            rgb243 = render_9x9_frame(lib, idx, t_ms, None)
            board_imgs.append(render_board_32x32(rgb243, layout=args.board_layout))
        board_path = OUT_BOARD_DIR / f"{idx + 1:02d}_{anim_id}_32x32.gif"
        save_gif(board_imgs, board_path, b_delay)

        print(
            f"  [{idx + 1:02d}] {anim_id:15s} period={period_ms:5d}ms | "
            f"preview: {p_frames:3d}f x {p_delay:2d}ms ({preview_path.stat().st_size // 1024:3d}KB) | "
            f"32x32: {b_frames:2d}f x {b_delay:3d}ms ({board_path.stat().st_size:5d}B)"
        )

    # 3) 2x4 8-in-1 overview GIF
    overview_path = OUT_PREVIEW_DIR / "thinking_8in1_overview.gif"
    ov_frames, ov_delay = export_overview_gif(lib, infos, overview_path)
    print(
        f"\n  [8in1] {overview_path} : {ov_frames}f x {ov_delay}ms "
        f"({overview_path.stat().st_size // 1024}KB)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
