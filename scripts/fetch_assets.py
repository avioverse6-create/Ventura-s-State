#!/usr/bin/env python3
"""Fetch CC0 ambientCG materials and a Poly Haven cloud panorama for the Android build."""
import io, os, zipfile, requests, json, struct, base64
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

def glb_mesh(url, prefix, target_height):
    response = requests.get(url, headers=HEADERS, timeout=180)
    response.raise_for_status()
    data = response.content
    if data[:4] != b"glTF":
        raise RuntimeError(f"{prefix}: not a GLB file")
    json_len = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + json_len].decode("utf-8").rstrip(" \\0"))
    bin_start = 20 + json_len + 8
    binary = data[bin_start:]

    primitive = doc["meshes"][0]["primitives"][0]
    def accessor(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        types = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
        components = types[a["type"]]
        fmt, size = {5121: ("B", 1), 5123: ("H", 2), 5125: ("I", 4), 5126: ("f", 4)}[a["componentType"]]
        stride = view.get("byteStride", components * size)
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        return [struct.unpack_from("<" + fmt * components, binary, start + i * stride)
                for i in range(a["count"])]

    positions = accessor(primitive["attributes"]["POSITION"])
    uv_index = primitive["attributes"].get("TEXCOORD_0")
    uvs = accessor(uv_index) if uv_index is not None else [(0.0, 0.0)] * len(positions)
    indices = accessor(primitive["indices"]) if "indices" in primitive else [(i,) for i in range(len(positions))]
    indices = [int(x[0]) for x in indices]

    min_x = min(p[0] for p in positions); max_x = max(p[0] for p in positions)
    min_y = min(p[1] for p in positions); max_y = max(p[1] for p in positions)
    min_z = min(p[2] for p in positions); max_z = max(p[2] for p in positions)
    scale = target_height / max(0.001, max_y - min_y)
    cx = (min_x + max_x) * 0.5; cz = (min_z + max_z) * 0.5

    vertices = bytearray()
    for idx in indices:
        p = positions[idx]; uv = uvs[idx]
        x = (p[0] - cx) * scale
        y = (p[1] - min_y) * scale
        z = (p[2] - cz) * scale
        vertices.extend(struct.pack("<8f", x, y, z, uv[0], 1.0 - uv[1], 1.0, 1.0, 1.0))
    MODEL_OUT = "app/src/main/assets/models"
    os.makedirs(MODEL_OUT, exist_ok=True)
    with open(os.path.join(MODEL_OUT, prefix + ".mesh"), "wb") as out:
        out.write(b"VSM1" + struct.pack("<I", len(indices)) + vertices)

    material_index = primitive.get("material", 0)
    material = doc.get("materials", [{}])[material_index]
    base_tex = material.get("pbrMetallicRoughness", {}).get("baseColorTexture", {})
    image_index = doc.get("textures", [{}])[base_tex.get("index", 0)].get("source", 0)
    image = doc["images"][image_index]
    if "bufferView" in image:
        view = doc["bufferViews"][image["bufferView"]]
        start = view.get("byteOffset", 0)
        image_bytes = binary[start:start + view["byteLength"]]
    else:
        uri = image["uri"]
        image_bytes = base64.b64decode(uri.split(",", 1)[1])
    with Image.open(io.BytesIO(image_bytes)) as im:
        im = im.convert("RGB")
        im.thumbnail((256, 256), Image.Resampling.LANCZOS)
        im.save(os.path.join(OUT, prefix + ".ppm"), format="PPM")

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
glb_mesh(
    "https://cdn.mint.gg/owned-artifacts/05b0e4a6592a82a5a224eeb6b5b90fedd472483c7d316b5e7f5820cb823233da",
    "house", 3.8
)
glb_mesh(
    "https://cdn.mint.gg/owned-artifacts/3e0e871f942dffad12d1f0ab5a36ac2062cb85eaf1a055085161f86c0555c198",
    "tree", 4.0
)
print("CC0 materials, sky, house and tree models installed.")
