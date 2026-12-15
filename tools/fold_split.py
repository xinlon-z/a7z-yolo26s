"""Bypass complete, ordered two-way splits in YOLO26s Acuity concat inputs."""
import json
from pathlib import Path
import sys


def fold(layers):
    changed = []
    for name, layer in layers.items():
        inputs = layer["inputs"]
        if layer["op"] != "concat" or len(inputs) < 2:
            continue
        first, second = inputs[:2]
        if not first.startswith("@") or not first.endswith(":out0") or second != first[:-1] + "1":
            continue
        src = layers[first[1:].rsplit(":", 1)[0]]
        if src["op"] != "split" or src["outputs"] != ["out0", "out1"] or len(src["inputs"]) != 1:
            continue
        params = src["parameters"]
        if params.get("unstack") or params["dim"] != layer["parameters"]["dim"]:
            continue
        # Keep the split for independent consumers of the individual branches.
        layer["inputs"] = src["inputs"] + inputs[2:]
        changed.append(name)
    return changed


if __name__ == "__main__":
    path = Path(sys.argv[1])
    graph = json.loads(path.read_text())
    layers = graph["Layers"]
    if [v["parameters"]["shape"] for v in layers.values() if v["op"] == "input"] != [[1, 3, 384, 640]]:
        sys.exit("Expected the rectangular YOLO26s graph")
    changes = fold(layers)
    if len(changes) != 8:
        sys.exit(f"Expected eight folds, got {len(changes)}. Graph unchanged on disk.")
    path.write_text(json.dumps(graph, indent=2))
    print(*changes, sep="\n")
