"""Generate temporary models and reference payloads with the paired SHARC tools."""
import json
from pathlib import Path
import random
import subprocess
import sys

out = Path(sys.argv[1]).resolve()
sys.path.insert(0, str(Path(sys.argv[2]).parent / "tests" / "nam"))
from test_nam_a2_convert import converter, make_model, make_container


def write(name, model):
    text = json.dumps(model, ensure_ascii=False, allow_nan=False, indent=1)
    # Exercise integer negative zero and explicit positive exponents.
    text = text.replace(' 0,', ' -0,').replace(' 1.25,', ' 0.125E+01,')
    (out / name).write_text(text.replace('"weights"', r'"we\u0069ghts"'), encoding="utf-8")


def reference(name, model, variant):
    blob, _ = converter.convert_model(model, variant)
    (out / name).write_bytes(blob[converter.HEADER_SIZE:])


def supported(width, variant):
    model = make_model(width)
    rng = random.Random(width)
    weights = [rng.uniform(-1, 1) for _ in model["weights"]]
    weights[:10] = [0, -0.0, 1.25, 1e-39, -1.40129846e-45, 3.4028235e38, -7e-12,
                    1e-100, 1.0000000596046448, -32768]
    model["weights"] = weights
    model["metadata"] = {"name": 'Гитара 🎸 "test"\\\n', "weights": [False],
                         "noise": [{"nested": "x" * 10000}, None, True]}
    model = dict(reversed(model.items()))
    write(variant, model)
    reference(variant + ".raw", model, variant)
    return model


lite = supported(3, "lite")
full = supported(8, "full")
both = make_container()
items = both["config"]["submodels"]
items[0]["model"], items[1]["model"] = full, lite
items.insert(0, {"model": {"architecture": "LSTM", "weights": []}, "max_value": 0.1})
items.insert(1, {"model": make_model(8), "max_value": 0.2})
items[1]["model"]["config"]["layers"][0]["dilations"][2] += 1
both = dict(reversed(both.items()))
write("both", both)
for variant in ["full", "lite"]:
    reference("both." + variant, both, variant)

items.append({"model": full, "max_value": 1.2})
write("ambiguous", both)

for name, maximum in [("decreasing", 0.4), ("coverage", 0.99)]:
    container = make_container()
    container["config"]["submodels"][1]["max_value"] = maximum
    write(name, container)

for name, key, value in [
    ("rate", "sample_rate", 44100), ("arch", "architecture", "LSTM"),
    ("count", "weights", [0.1] * 1870), ("extra", "weights", [0] * 1872),
    ("bad_type", "weights", [False] + [0] * 1870),
    ("overflow", "weights", [0] * 1870 + [1e99]),
]:
    write(name, {**make_model(3), key: value})

for name, change in [
    ("dilation", {"dilations": [1] * 23}), ("kernels", {"kernel_sizes": []}),
    ("activation", {"activation": [dict(type="Tanh")] * 23}),
    ("head", {"head": {"bias": False}}), ("projection", {"layer1x1": None}),
    ("film", {"input_mixin_post_film": {"active": True}}),
    ("gated", {"gated": True}), ("bottleneck", {"bottleneck": 8})
]:
    model = make_model(3)
    model["config"]["layers"][0].update(change)
    write(name, model)

text = (out / "lite").read_text(encoding="utf-8")
(out / "duplicate").write_text('{"sample_rate":48000,' + text[1:], encoding="utf-8")
(out / "truncated").write_text(text[:-1], encoding="utf-8")
(out / "trailing").write_text(text + " []", encoding="utf-8")


def check_file(path):
    model = json.loads(path.read_text(encoding="utf-8"))
    variants = []
    for variant in ["full", "lite"]:
        try:
            reference("expected", model, variant)
        except converter.ModelError:
            continue
        subprocess.run([out / "test_reader", path, variant, out / "expected"], check=True)
        variants.append(variant)
    if not variants:
        raise ValueError(f"{path}: no supported A2 model in the reference converter")
    print(f"PASS {path} ({', '.join(variants)})")


subprocess.run([out / "test_reader"], cwd=out, check=True)
check_file(out / "both")
for arg in sys.argv[3:]:
    check_file(Path(arg))
