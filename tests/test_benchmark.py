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
