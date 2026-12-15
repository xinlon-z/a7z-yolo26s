"""Check the actual Git payload, including archives without Git LFS."""
import hashlib
from pathlib import Path
import unittest


class ReferenceModel(unittest.TestCase):
    def test_payload(self):
        root = Path(__file__).resolve().parents[1]
        expected, name = (root / "models/SHA256SUMS").read_text().split()
        self.assertEqual(name, "models/yolo26s_6_pcq_a733.nb")
        payload = (root / name).read_bytes()
        self.assertEqual(len(payload), 9350032)
        self.assertEqual(hashlib.sha256(payload).hexdigest(), expected)
        self.assertIn(expected, (root / "docs/benchmarks.md").read_text())
        self.assertGreater((root / "tests/smoke.mp4").stat().st_size, 0)

    def test_rectangular_models(self):
        root = Path(__file__).resolve().parents[1]
        for suffix, model in [("rect", "384"), ("join", "384_join")]:
            with self.subTest(model=model):
                manifest = root / f"models/SHA256SUMS.{suffix}"
                digest, path = manifest.read_text().split()
                self.assertEqual(path, f"models/yolo26s_6_{model}_pcq_a733.nb")
                self.assertEqual(hashlib.sha256((root / path).read_bytes()).hexdigest(), digest)
