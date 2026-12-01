#!/usr/bin/env python3
"""Fetch CC0 ambientCG materials and a Poly Haven cloud panorama for the Android build."""
import io, os, zipfile, requests
from PIL import Image

OUT = "app/src/main/assets/textures"
os.makedirs(OUT, exist_ok=True)
HEADERS = {"User-Agent": "VenturaState-AssetPipeline/1.0"}

def ambientcg(asset_id, target):
    url = f"https://ambientcg.com/get?file={asset_id}_1K-JPG.zip"
    response = requests.get(url, headers=HEADERS, timeout=180)
    response.raise_for_status()
    with zipfile.ZipFile(io.BytesIO(response.content)) as archive:
        candidates = [n for n in archive.namelist()
                      if n.lower().endswith((".jpg", ".jpeg", ".png"))
                      and ("color" in n.lower() or "diffuse" in n.lower() or "albedo" in n.lower())]
        if not candidates:
            raise RuntimeError(f"No base-colour image in {asset_id} archive")
        with Image.open(archive.open(candidates[0])) as im:
            im = im.convert("RGB")
            im.thumbnail((256, 256), Image.Resampling.LANCZOS)
            im.save(os.path.join(OUT, target), format="PPM")

def sky_panorama():
    data = requests.get("https://api.polyhaven.com/files/cloud_layers", headers=HEADERS, timeout=60).json()
    url = data.get("tonemapped", {}).get("url")
    if not url:
        raise RuntimeError("Poly Haven Cloud Layers panorama URL missing")
    response = requests.get(url, headers=HEADERS, timeout=180)
    response.raise_for_status()
    with Image.open(io.BytesIO(response.content)) as im:
        im = im.convert("RGB").resize((512, 256), Image.Resampling.LANCZOS)
        im.save(os.path.join(OUT, "sky.ppm"), format="PPM")

for asset, target in [
    ("Ground013", "ground.ppm"),
    ("Asphalt002", "path.ppm"),
    ("Bricks003", "wall.ppm"),
    ("Tiles001", "roof.ppm"),
    ("Bark001", "bark.ppm"),
]:
    ambientcg(asset, target)
sky_panorama()
print("CC0 ambientCG materials and Poly Haven Cloud Layers panorama installed.")
