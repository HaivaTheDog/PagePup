"""Generate dog art options with PixelLab's generate-image-v2 (1-bit palette).

Usage: PIXELLAB_API_TOKEN=... python3 scripts/dog_art/pixellab_generate.py NAME OUT_DIR

NAME is a key in scripts/dog_art/pixellab_prompts.json. Every option is saved as
OUT_DIR/NAME/NN.png with a numbered contact sheet. Pick one, then snap it into
assets/dog/ at the size docs/dog-companion.md lists and run png_to_dog_sprites.py.
A Pro batch costs about 10 generations; a Tier 1 plan runs 8 jobs at once.
"""
import json, os, sys, time, base64, urllib.request, pathlib
from PIL import Image
API = "https://api.pixellab.ai/v2"
HDR = {"Content-Type": "application/json",
       "Authorization": "Bearer " + os.environ.get("PIXELLAB_API_TOKEN", "proxy-injected")}

def call(method, path, body=None):
    req = urllib.request.Request(API + path, method=method, headers=HDR,
                                 data=json.dumps(body).encode() if body is not None else None)
    try:
        with urllib.request.urlopen(req, timeout=120) as r:
            return json.loads(r.read())
    except urllib.error.HTTPError as e:
        sys.exit(f"HTTP {e.code}: {e.read()[:800]!r}")

def balance():
    return call("GET", "/balance")["subscription"]["generations"]

def run(name, body, out):
    out = pathlib.Path(out) / name
    out.mkdir(parents=True, exist_ok=True)
    before = balance()
    job = call("POST", "/generate-image-v2", body)
    jid = job.get("background_job_id") or job.get("id")
    print("job", jid, flush=True)
    while True:
        time.sleep(8)
        st = call("GET", f"/background-jobs/{jid}")
        if st.get("status") in ("completed", "failed", "error"):
            break
    if st["status"] != "completed":
        sys.exit(f"job failed: {json.dumps(st)[:800]}")
    (out / "raw.json").write_text(json.dumps({k: v for k, v in st.items() if k != "last_response"}))
    imgs = st["last_response"].get("images") or []
    saved = []
    for i, im in enumerate(imgs):
        b = im.get("base64") if isinstance(im, dict) else im
        if b.startswith("data:"): b = b.split(",", 1)[1]
        p = out / f"{i:02d}.png"
        p.write_bytes(base64.b64decode(b))
        saved.append(p)
    # Contact sheet at 3x on light grey so transparency shows, numbered.
    from PIL import ImageDraw
    ims = [Image.open(p).convert("RGBA") for p in saved]
    w, h = ims[0].size
    cols = 4
    s = 3
    rows = (len(ims) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (w * s + 10) + 10, rows * (h * s + 26) + 10), (200, 200, 200))
    d = ImageDraw.Draw(sheet)
    for i, im in enumerate(ims):
        x = 10 + (i % cols) * (w * s + 10); y = 10 + (i // cols) * (h * s + 26)
        bg = Image.new("RGBA", im.size, (235, 235, 235, 255)); bg.alpha_composite(im)
        sheet.paste(bg.convert("RGB").resize((w * s, h * s), Image.NEAREST), (x, y + 16))
        d.text((x, y), str(i), fill=(0, 0, 0))
    sheet.save(out / "sheet.png")
    after = balance()
    print(f"{len(saved)} images, cost {before - after} generations, {after} left", flush=True)

def with_style(body):
    """Replaces a "style_image" path with the base64 reference the API wants."""
    ref = body.get("style_image")
    if isinstance(ref, str):
        from PIL import Image
        w, h = Image.open(ref).size
        data = base64.b64encode(open(ref, "rb").read()).decode()
        body["style_image"] = {"image": {"type": "base64", "base64": data, "format": "png"},
                               "size": {"width": w, "height": h}}
    return body

if __name__ == "__main__":
    prompts = json.load(open(pathlib.Path(__file__).with_name("pixellab_prompts.json")))
    run(sys.argv[1], with_style(prompts[sys.argv[1]]), sys.argv[2])
