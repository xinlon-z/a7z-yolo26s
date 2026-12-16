"""Run the board binary repeatedly. Require identical per-frame CSV results."""
import argparse
import csv
import hashlib
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import tempfile


def validate(path, frames, expected_boxes):
    digest = hashlib.sha256()
    previous = 0
    count = 0
    with path.open("rb") as stream:
        if stream.readline().strip() != b"frame,class_id,confidence,x1,y1,x2,y2":
            raise ValueError("Unexpected CSV header")
        for raw in stream:
            digest.update(raw)
            frame, label, *data = next(csv.reader([raw.decode("ascii")]))
            score, x1, y1, x2, y2 = map(float, data)
            if not (1 <= int(frame) <= frames and previous <= int(frame)
                    and 0 <= int(label) < 80 and 0 <= score <= 1
                    and 0 <= x1 <= x2 < 1280 and 0 <= y1 <= y2 < 720):
                raise ValueError(f"Invalid detection on line {count + 2}")
            previous = int(frame)
            count += 1
    if count != expected_boxes:
        raise ValueError("CSV and reported box counts disagree")
    return digest.hexdigest()


MODELS = {
    "square": ("yolo26s_6_pcq_a733.nb", "build/a7z-yolo26s"),
    "rect-original": ("yolo26s_6_384_pcq_a733.nb", "build/a7z-yolo26s-rect"),
    "rect": ("yolo26s_6_384_join_pcq_a733.nb", "build/a7z-yolo26s-rect"),
}


def binary_for(model):
    for name, binary in MODELS.values():
        if Path(model).name == name:
            return binary
    return "build/a7z-yolo26s"


def benchmark(args, model, binary, expected=None):
    totals = []
    counts = args.frames
    with tempfile.TemporaryDirectory() as directory:
        for run in range(args.runs):
            output = Path(directory) / f"{run}.csv"
            result = subprocess.run([binary, str(model), args.video, str(output)],
                                    text=True, stderr=subprocess.PIPE)
            if result.returncode:
                raise SystemExit(result.stderr or f"Detector returned {result.returncode}")
            summary = re.search(r"frames=(\d+) boxes=(\d+) elapsed_ms=([\d.]+) fps=([\d.]+)",
                                result.stderr)
            if not summary:
                raise SystemExit("Missing summary")
            frames, boxes = map(int, summary.group(1, 2))
            fps = float(summary[4])
            if not frames or not math.isfinite(fps) or fps <= 0:
                raise SystemExit("Invalid performance counters")
            if counts is not None and frames != counts:
                raise SystemExit(f"Expected {counts} frames, got {frames}")
            counts = frames
            actual = validate(output, frames, boxes)
            print(f"run={run + 1} {summary[0]} sha256={actual}", flush=True)
            if expected is not None and actual != expected:
                raise SystemExit("Detection records differ")
            expected = actual
            totals.append(fps)
    median = statistics.median(totals)
    print(f"median_fps={median:.3f}")
    return median, counts, expected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", nargs="?", help="NBG file, omit with --suite")
    parser.add_argument("video")
    parser.add_argument("--suite", action="store_true", help="Compare all three bundled graphs")
    parser.add_argument("--binary", help="Override binary selection for a single model")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--frames", type=int, help="Expected input frame count")
    parser.add_argument("--digest", help="Expected SHA256 of CSV rows excluding header")
    args = parser.parse_args()
    if args.runs < 1 or (args.frames is not None and args.frames < 1):
        parser.error("Run and frame counts must be positive")
    if args.suite and (args.model or args.binary or args.digest):
        parser.error("--suite uses bundled models, binaries and independent CSV checks")
    if not args.suite and not args.model:
        parser.error("Specify MODEL VIDEO or --suite VIDEO")
    if "VIP_LIB" in os.environ or "ZOO" in os.environ:
        lib = os.environ.get("VIP_LIB") or str(Path(os.environ.get("ZOO", "")) /
                                                "common/npuruntime/lib_linux_aarch64/A733")
        os.environ["LD_LIBRARY_PATH"] = os.pathsep.join(
            filter(None, (lib, os.environ.get("LD_LIBRARY_PATH"))))
    if not args.suite:
        benchmark(args, args.model, args.binary or binary_for(args.model), args.digest)
        return
    results = {}
    for mode, (name, binary) in MODELS.items():
        print(f"mode={mode} model={name}", flush=True)
        fps, args.frames, digest = benchmark(args, Path("models") / name, binary)
        results[mode] = (fps, digest)
    for mode, (fps, _) in results.items():
        print(f"{mode} median_fps={fps:.3f}")
    same = results["rect-original"][1] == results["rect"][1]
    print(f"rectangular_csv_match={same}")


if __name__ == "__main__":
    main()
