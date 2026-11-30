"""Convert Cassini ISS RGB and Voyager 2 UVS archive products into render textures."""

import argparse
from pathlib import Path

import numpy as np
from PIL import Image


def cassini_clouds(source, output):
    width, height = 3601, 1801
    with source.open("rb") as file:
        header = file.read(2880).decode("ascii")
    if "BITPIX  = -32" not in header or "NAXIS1  = 3601" not in header or "NAXIS2  = 1801" not in header:
        raise ValueError("Expected the Cassini ISS original Saturn RGB FITS image")
    # The FITS raster matches the archive preview: north up, west longitude
    # decreasing left to right. The last column repeats the zero meridian.
    fits = np.memmap(source, mode="r", dtype=">f4", offset=2880, shape=(3, height, width))
    clouds = np.asarray(fits[:, :, :-1], dtype=np.float32).transpose(1, 2, 0)
    latitude = np.linspace(90, -90, height)
    valid = np.isfinite(clouds).all(axis=2) & (clouds > 0).all(axis=2)
    # Fill the ring's shadow in the source observation so the renderer can
    # cast its own shadow for the current Sun angle.
    valid[(latitude >= -18) & (latitude <= -2)] = False
    rows = np.arange(height)
    for column in range(width - 1):
        available = valid[:, column]
        for channel in range(3):
            clouds[:, column, channel] = np.interp(rows, rows[available], clouds[available, column, channel])
    Image.fromarray(np.uint8(np.clip(np.rint(clouds), 0, 255))).save(output)


def ring_opacity(source, output):
    samples = np.loadtxt(source, delimiter=",")
    radii, _, _, depth, lower, _ = samples.T
    if not np.allclose(np.diff(radii), 5) or radii[0] != 73665 or radii[-1] != 137890:
        raise ValueError("Expected the 5 km egress profile for delta Scorpii")
    uncertainty = np.clip(depth - lower, 0, 0.15)
    tau = np.clip(depth - uncertainty * 0.55, 0, 4.8)
    tau[(radii < 74658) | (radii > 136780)] = 0
    opacity = -np.expm1(-tau)
    pixel_km = 75000 / 8192
    centers = 66000 + (np.arange(8192) + .5) * pixel_km
    filtered = sum(np.interp(centers + part * pixel_km, radii, opacity, left=0, right=0)
                   for part in (-.375, -.125, .125, .375)) / 4
    Image.fromarray(np.uint8(np.rint(filtered[None, :] * 255))).save(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cassini_fits", type=Path)
    parser.add_argument("voyager_tab", type=Path)
    args = parser.parse_args()
    directory = Path(__file__).parent
    cassini_clouds(args.cassini_fits, directory / "cassini-clouds.png")
    ring_opacity(args.voyager_tab, directory / "ring-opacity.png")
