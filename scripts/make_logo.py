#!/usr/bin/env python3
"""Draws module/branding/crosscale-icon.svg as the 120x120 black and white picture of the
start and sleep screens, module/branding/Logo.h. Needs: pip install resvg-py pillow"""
import io
from pathlib import Path

import resvg_py
from PIL import Image

SIZE = 120
OVERSAMPLING = 4
BYTES_PER_LINE = 15
FOLDER = Path(__file__).resolve().parent.parent / "module" / "branding"

drawing = resvg_py.svg_to_bytes(svg_string=(FOLDER / "crosscale-icon.svg").read_text(), width=SIZE * OVERSAMPLING,
                                height=SIZE * OVERSAMPLING)
picture = Image.open(io.BytesIO(bytes(drawing))).convert("RGBA")
paper = Image.new("RGBA", picture.size, "white")
paper.alpha_composite(picture)
small = paper.convert("L").resize((SIZE, SIZE), Image.Resampling.BOX).point(lambda value: 255 if value > 127 else 0)
# CrossPoint copies pictures to the panel as they are, and the panel lies on its side.
data = small.transpose(Image.Transpose.ROTATE_90).convert("1").tobytes()

lines = [", ".join(f"0x{byte:02x}" for byte in data[i : i + BYTES_PER_LINE]) for i in range(0, len(data), BYTES_PER_LINE)]
(FOLDER / "Logo.h").write_text(f"""#pragma once

#include <cstdint>

// Made from crosscale-icon.svg by scripts/make_logo.py. One bit per pixel, 1 is white.
namespace branding {{

constexpr char NAME[] = "Crosscale";
constexpr int LOGO_SIZE = {SIZE};
// clang-format off
constexpr uint8_t LOGO[] = {{
    {(",{}    ".format(chr(10))).join(lines)}}};
// clang-format on

}}  // namespace branding
""")
