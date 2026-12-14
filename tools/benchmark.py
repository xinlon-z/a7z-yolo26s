"""Run the board binary repeatedly. Require identical per-frame CSV results."""
import argparse
import csv
import hashlib
import math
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model")
    parser.add_argument("video")
    parser.add_argument("--binary", default="build/a7z-yolo26s")
    parser.add_argument("--runs", type=int, default=3)
    parser.add_argument("--frames", type=int, help="Expected input frame count")
    parser.add_argument("--digest", help="Expected SHA256 of CSV rows excluding header")
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("--runs must be positive")
    expected = args.digest
    totals = []
    counts = args.frames
    with tempfile.TemporaryDirectory() as directory:
        for run in range(args.runs):
            output = Path(directory) / f"{run}.csv"
            result = subprocess.run([args.binary, args.model, args.video, str(output)],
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
    print(f"median_fps={statistics.median(totals):.3f}")


if __name__ == "__main__":
    main()
