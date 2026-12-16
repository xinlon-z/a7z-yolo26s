import hashlib
from pathlib import Path
import tempfile
import unittest

from tools.benchmark import validate


class CsvTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.file = Path(directory.name) / "boxes.csv"
        self.header = b"frame,class_id,confidence,x1,y1,x2,y2\n"

    def test_empty_frames_and_digest(self):
        rows = b"2,79,0.8,1,2,30,40\n"
        self.file.write_bytes(self.header + rows)
        self.assertEqual(validate(self.file, 3, 1), hashlib.sha256(rows).hexdigest())
        with self.assertRaises(ValueError):
            validate(self.file, 3, 2)

    def test_bad_data(self):
        for row in [b"4,1,1,0,0,5,5", b"1,80,1,0,0,2,2", b"1,0,nan,0,0,1,2",
                    b"1,0,1,4,3,2,5", b"1,1,1,0,0,1280,720"]:
            with self.subTest(row=row), self.assertRaises(ValueError):
                self.file.write_bytes(self.header + row)
                validate(self.file, 3, 1)


class RunnerTest(unittest.TestCase):
    def test_suite(self):
        from unittest.mock import patch
        from tools import benchmark

        def result(args, model, binary):
            self.assertEqual(args.video, "clip.mp4")
            if "384" in model.name:
                self.assertEqual(binary, "build/a7z-yolo26s-rect")
                self.assertEqual(args.frames, 600)
                return 60, 600, "rect"
            self.assertEqual(binary, "build/a7z-yolo26s")
            return 32, 600, "square"

        with patch("sys.argv", ["benchmark.py", "--suite", "clip.mp4"]), \
                patch.object(benchmark, "benchmark", side_effect=result) as run, \
                patch("builtins.print") as output:
            benchmark.main()
            self.assertEqual(run.call_count, 3)
            output.assert_called_with("rectangular_csv_match=True")

    def test_single_model(self):
        from unittest.mock import patch
        from tools import benchmark

        model = "models/yolo26s_6_384_join_pcq_a733.nb"
        for flags, expected in [([], "build/a7z-yolo26s-rect"), (["--binary", "custom"], "custom")]:
            with patch("sys.argv", ["benchmark.py", model, "clip.mp4", "--digest", "abc", *flags]), \
                    patch.object(benchmark, "benchmark") as run:
                benchmark.main()
                self.assertEqual(run.call_args[0][1:], (model, expected, "abc"))
