"""Preview a PNG in the B6neo's RGB565 or RGB332 color mode."""

import argparse
from pathlib import Path
import tkinter as tk

try:
    from PIL import Image, ImageTk
except ImportError:
    raise SystemExit("Install Pillow with: python -m pip install Pillow")


def preview_colors(image: Image.Image, depth: int) -> Image.Image:
    """Quantize RGB channels as the firmware does and preserve PNG transparency."""
    red, green, blue, alpha = image.convert("RGBA").split()
    if depth == 8:
        # Expand LVGL's RGB332 channels to the panel's RGB565 channels.
        red = red.point([(value << 2) | (value >> 1) for value in (i >> 5 for i in range(256))])
        green = green.point([9 * (i >> 5) for i in range(256)])
        blue = blue.point([(value << 3) | (value << 1) | (value >> 1) for value in (i >> 6 for i in range(256))])
    else:
        red = red.point([i >> 3 for i in range(256)])
        green = green.point([i >> 2 for i in range(256)])
        blue = blue.point([i >> 3 for i in range(256)])

    # Scale the panel's RGB565 values for display on the computer.
    red = red.point([(i << 3) | (i >> 2) if i < 32 else 255 for i in range(256)])
    green = green.point([(i << 2) | (i >> 4) if i < 64 else 255 for i in range(256)])
    blue = blue.point([(i << 3) | (i >> 2) if i < 32 else 255 for i in range(256)])
    return Image.merge("RGBA", (red, green, blue, alpha))


def show_preview(image: Image.Image, name: str, depth: int) -> None:
    window = tk.Tk()
    window.title(f"B6neo color preview — {name}")
    selection = tk.IntVar(window, value=depth)
    controls = tk.Frame(window)
    controls.pack(pady=5)
    view = tk.Label(window, background="#808080")
    view.pack(padx=8, pady=(0, 8))

    def refresh() -> None:
        result = preview_colors(image, selection.get())
        result.thumbnail(
            (window.winfo_screenwidth() - 80, window.winfo_screenheight() - 160),
            Image.Resampling.NEAREST,
        )
        photo = ImageTk.PhotoImage(result, master=window)
        view.configure(image=photo)
        view.image = photo

    for bits, label in ((16, "16-bit RGB565"), (8, "8-bit RGB332")):
        tk.Radiobutton(controls, text=label, variable=selection, value=bits, command=refresh).pack(side="left")

    refresh()
    window.mainloop()


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("png", type=Path, help="PNG file to preview")
    parser.add_argument("--depth", type=int, choices=(16, 8), default=16, help="initial color depth (default: 16)")
    args = parser.parse_args()

    try:
        with Image.open(args.png, formats=("PNG",)) as source:
            image = source.convert("RGBA")
        show_preview(image, args.png.name, args.depth)
    except (OSError, tk.TclError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
