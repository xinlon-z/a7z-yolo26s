"""Export the six raw YOLO26s heads on a development machine."""
import argparse
import os
from pathlib import Path
import shutil
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("weights", type=Path, help="Trusted Ultralytics yolo26s.pt")
    parser.add_argument("output", type=Path, help="New .onnx file")
    args = parser.parse_args()
    if not args.weights.is_file() or args.output.exists():
        parser.error("Specify an existing weights file and a new output path")
    os.environ["YOLO_AUTOINSTALL"] = "False"
    import onnx
    from ultralytics import YOLO

    heads = [f"/model.23/Reshape{suffix}_output_0" for suffix in ("", "_1", "_2", "_3", "_4", "_5")]
    with tempfile.TemporaryDirectory() as work:
        pt = Path(work) / "yolo26s.pt"
        shutil.copyfile(args.weights, pt)
        raw = YOLO(str(pt)).export(format="onnx", imgsz=(384,640), opset=16, simplify=True,
                                   dynamic=False, device="cpu")
        out = Path(work) / "yolo26s_6.onnx"
        onnx.utils.extract_model(str(raw), str(out), ["images"], heads)
        graph = onnx.load(out)
        onnx.checker.check_model(graph)
        shapes = [[d.dim_value for d in v.type.tensor_type.shape.dim] for v in graph.graph.output]
        expected = [[1, channels, cells] for channels in (4, 80) for cells in (3840, 960, 240)]
        if shapes != expected:
            raise ValueError(f"Unexpected YOLO26s output shapes: {shapes}")
        with args.output.open("xb") as dest:
            dest.write(out.read_bytes())


if __name__ == "__main__":
    main()
