"""Paint tools shared by the texture scripts. Runs in Blender's Python (numpy only).

Images are float arrays, height x width x channels, 0 to 1, in sRGB as painted. Every filter wraps round, so a
texture that tiles still tiles afterwards.
"""
import os
import bpy
import numpy as np

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
RAW = os.path.join(ROOT, "Saved", "Art", "raw", "polyhaven")
OUT = os.path.join(ROOT, "Saved", "Art", "out")
LUMA = np.array([0.30, 0.59, 0.11], dtype=np.float32)


def load(name, side=None):
    image = bpy.data.images.load(os.path.join(RAW, name), check_existing=False)
    image.colorspace_settings.name = "Non-Color"  # The numbers as stored, not turned into light.
    if side and image.size[0] != side:
        image.scale(side, side)
    width, height = image.size
    pixels = np.empty(width * height * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(height, width, 4)[:, :, :3]


def save(name, colour, alpha=None):
    height, width = colour.shape[:2]
    pixels = np.ones((height, width, 4), dtype=np.float32)
    pixels[:, :, :3] = np.clip(colour, 0, 1)
    if alpha is not None:
        pixels[:, :, 3] = np.clip(alpha, 0, 1)
    os.makedirs(OUT, exist_ok=True)
    image = bpy.data.images.new(name, width, height, alpha=True)
    image.alpha_mode = "CHANNEL_PACKED"
    image.colorspace_settings.name = "Non-Color"
    image.pixels.foreach_set(pixels.ravel())
    image.filepath_raw = os.path.join(OUT, name + ".png")
    image.file_format = "PNG"
    image.save()
    bpy.data.images.remove(image)
    print("painted", name, width, height)


def smooth(low, high, value):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def _offsets(shape):
    height, width = shape[:2]
    y = np.minimum(np.arange(height), height - np.arange(height)) * np.where(np.arange(height) <= height // 2, 1, -1)
    x = np.minimum(np.arange(width), width - np.arange(width)) * np.where(np.arange(width) <= width // 2, 1, -1)
    return np.meshgrid(y.astype(np.float32), x.astype(np.float32), indexing="ij")


def _convolve(image, kernel_f):
    if image.ndim == 2:
        return np.fft.irfft2(np.fft.rfft2(image) * kernel_f, s=image.shape).astype(np.float32)
    return np.stack([_convolve(image[:, :, c], kernel_f) for c in range(image.shape[2])], axis=2)


def blur(image, radius):
    y, x = _offsets(image.shape)
    kernel = np.exp(-(x * x + y * y) / (2 * radius * radius))
    return _convolve(image, np.fft.rfft2(kernel / kernel.sum()))


def brush(image, radius, sharp=8.0, sectors=8):
    """Generalised Kuwahara: each point takes the colour of its calmest neighbouring side, as a loaded brush would."""
    y, x = _offsets(image.shape)
    around = np.exp(-(x * x + y * y) / (2 * (radius * 0.5) ** 2)) * (x * x + y * y <= radius * radius)
    angle = np.arctan2(y, x)
    total = np.zeros_like(image)
    weights = np.zeros(image.shape[:2], dtype=np.float32)
    size = image.shape[:2]
    # The image is taken apart once; each side then needs only its own kernel. Spread is judged on light and dark alone.
    luma = image @ LUMA
    colour_f = [np.fft.rfft2(image[:, :, c]) for c in range(3)]
    luma_f, square_f = np.fft.rfft2(luma), np.fft.rfft2(luma * luma)
    for sector in range(sectors):
        away = np.angle(np.exp(1j * (angle - 2 * np.pi * sector / sectors)))
        kernel = around * np.clip(np.cos(away * sectors / 4.0), 0, 1) * (np.abs(away) < 2 * np.pi / sectors)
        kernel[0, 0] = around[0, 0] / sectors
        kernel_f = np.fft.rfft2(kernel / kernel.sum())
        middle = np.fft.irfft2(luma_f * kernel_f, s=size)
        spread = np.sqrt(np.clip(np.fft.irfft2(square_f * kernel_f, s=size) - middle * middle, 0, None))
        weight = 1.0 / (1.0 + (spread * 60.0) ** sharp)
        for c in range(3):
            total[:, :, c] += np.fft.irfft2(colour_f[c] * kernel_f, s=size) * weight
        weights += weight
    return total / weights[:, :, None]


def noise(shape, cells, seed):
    """Smooth noise that tiles, mean 0, spread about 1. `cells` is the number of lumps across."""
    field = np.random.default_rng(seed).standard_normal(shape[:2]).astype(np.float32)
    field = blur(field, shape[1] / cells * 0.35)
    return (field - field.mean()) / field.std()


def palette(image, stops, keep=0.25, contrast=1.0):
    """Repaints by light and dark: `stops` run from shadow to light as sRGB. `keep` leaves some of the old colour."""
    luma = image @ LUMA
    rank = np.clip(0.5 + (luma - luma.mean()) / (luma.std() * 5.0) * contrast, 0, 1)
    stops = np.array(stops, dtype=np.float32) / 255.0
    at = rank * (len(stops) - 1)
    low = np.clip(at.astype(int), 0, len(stops) - 2)
    part = (at - low)[:, :, None]
    painted = stops[low] * (1 - part) + stops[low + 1] * part
    tint = image - luma[:, :, None]
    return painted + (tint - tint.mean(axis=(0, 1))) * keep


def shrink(image, side):
    step = image.shape[0] // side
    if step <= 1:
        return image
    rest = image.shape[2:]
    return image.reshape(side, step, side, step, *rest).mean(axis=(1, 3))


def edges(height, radius=3.0):
    """Light where a surface stands proud of what is round it, dark in the creases. About -1 to 1."""
    proud = height - blur(height, radius)
    return np.clip(proud / (proud.std() * 2.5 + 1e-6), -1, 1)
