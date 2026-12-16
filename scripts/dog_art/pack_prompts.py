"""Builds PixelLab generate-image-v2 specs for the SD pack poses of every pet.

Usage: pack_prompts.py stand|poses [OUT_DIR]   (run each spec with pixellab_generate.py)
The chosen options are listed in assets/dog/pack/picks.txt (spec name, option index).
"""
import json, base64, sys, pathlib
ROOT = pathlib.Path(__file__).resolve().parents[2]
A = ROOT / "assets" / "dog"
OUT = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "pack_specs")
OUT.mkdir(exist_ok=True)
TAIL = "bold clean black outline, 1-bit black and white pixel art, high quality detailed game sprite, no shading, flat, single character"

PETS = {
    "newfoundland": "newfoundland dog, huge fluffy dog with a thick shaggy solid black coat, broad head, small droopy ears, big bushy tail hanging down",
    "dalmatian": "dalmatian dog, slim athletic dog with a short white coat covered in black spots, floppy spotted ears, long thin tail",
    "corgi": "pembroke welsh corgi dog, long low body with very short legs, big upright pointed ears, fox-like face, white chest muzzle and paws, fluffy rear, tiny stub tail",
    "golden_retriever": "golden retriever dog, mostly white coat with black outline and feathered fur details, floppy ears, friendly face, long feathery tail",
    "chameleon": "chameleon lizard with a curled spiral tail, cone shaped eye turrets, crest on its head, scaly patterned skin, gripping a small wooden branch mounted on a little wooden stand",
}
POSES_DOG = {
    "stand": "standing on all four legs, side view facing right, full body",
    "sit": "sitting upright on its haunches, side view facing right, full body",
    "happy": "happy playful play-bow pose, front legs stretched forward and down, rear up, tail wagging high, mouth open smiling, side view facing right, full body",
    "sad": "lying down flat on its belly with its chin resting on its front paws, ears drooping, sad eyes, side view facing right, full body",
    "sleep": "curled up asleep in a ball with eyes closed, side view, full body",
}
POSES_CHAM = {
    "stand": "standing alert on the branch, side view facing right, full body, the branch and stand fully visible",
    "sit": "resting on the branch with its tail curled in a tight spiral around the branch, side view facing right, full body, the branch and stand fully visible",
    "happy": "happily shooting out its long sticky tongue to catch a fly, side view facing right, full body, the branch and stand fully visible",
    "sad": "drooping sadly flat along the branch, head hanging low, dull eyes, side view facing right, full body, the branch and stand fully visible",
    "sleep": "asleep on the branch with its eyes closed and tail curled, side view facing right, full body, the branch and stand fully visible",
}
STAGE = {
    "puppy": ("small cute {k} puppy, chubby round body, short stubby legs, big head, big eyes, ", 52),
    "adult": ("adult {k}, ", 64),
    "senior": ("very old elderly {k} with a grey white muzzle and eyebrows, slightly thinner, gentle tired eyes, ", 64),
}
CHAM_STAGE = {
    "puppy": ("tiny cute baby hatchling ", 52),
    "adult": ("adult ", 64),
    "senior": ("very old wrinkly elderly ", 64),
}

def img(path):
    b = open(path, "rb").read()
    from PIL import Image
    w, h = Image.open(path).size
    return {"type": "base64", "base64": base64.b64encode(b).decode(), "format": "png"}, {"width": w, "height": h}

def body(desc, size, style, ref, seed=7):
    si, ss = img(style)
    b = {"description": desc, "image_size": {"width": size, "height": size}, "no_background": True,
         "target_palette": {"colors": ["#000000", "#ffffff"], "name": "1-bit"}, "seed": seed,
         "style_image": {"image": si, "size": ss},
         "style_options": {"color_palette": False, "outline": True, "detail": True, "shading": True}}
    if ref:
        ri, rs = img(ref)
        b["reference_images"] = [{"image": ri, "size": rs,
                                  "usage_description": "this exact character: same markings, outline style and proportions"}]
    return b

def desc(pet, stage, pose):
    if pet == "chameleon":
        pre, size = CHAM_STAGE[stage]
        return pre + PETS[pet] + ", " + POSES_CHAM[pose] + ", " + TAIL, size
    pre, size = STAGE[stage]
    kind = pet.replace("_", " ")
    return pre.format(k=kind) + PETS[pet] + ", " + POSES_DOG[pose] + ", " + TAIL, size

def write(name, b):
    json.dump({"name": name, "body": b}, open(OUT / f"{name}.json", "w"))
    print(OUT / f"{name}.json")

if __name__ == "__main__":
    phase = sys.argv[1]
    husky = A / "pack" / "pets" / "husky_adult_stand.png"
    picks = A / "pack" / "pets"
    for pet in PETS:
        if phase == "stand":
            d, size = desc(pet, "adult", "stand")
            write(f"{pet}_adult_stand", body(d, size, husky, A / "dogs" / f"{pet}_adult.png"))
        else:
            ref = picks / f"{pet}_adult_stand.png"
            for stage in ("puppy", "adult", "senior"):
                for pose in POSES_DOG:
                    if stage == "adult" and pose == "stand":
                        continue
                    d, size = desc(pet, stage, pose)
                    if stage == "senior" and pose == "sit":
                        size = 64
                    write(f"{pet}_{stage}_{pose}", body(d, size, ref, ref))
