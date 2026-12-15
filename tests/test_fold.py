import unittest
from tools.fold_split import fold


class SplitFold(unittest.TestCase):
    def setUp(self):
        self.layers = {
            "s": dict(op="split", inputs=["@a:out0"], outputs=["out0", "out1"],
                      parameters={"dim": 3, "unstack": False}),
            "c": dict(op="concat", inputs=["@s:out0", "@s:out1", "@b:out0"],
                      parameters={"dim": 3}),
            "other": dict(op="swish", inputs=["@s:out1"]),
        }

    def test_only_ordered_pair(self):
        self.assertEqual(fold(self.layers), ["c"])
        self.assertEqual(self.layers["c"]["inputs"], ["@a:out0", "@b:out0"])
        self.assertEqual(self.layers["other"]["inputs"], ["@s:out1"])
        self.assertEqual(fold(self.layers), [])

    def test_rejects_incompatible_splits(self):
        params = self.layers["s"]["parameters"]
        params["dim"] = 1
        self.assertEqual(fold(self.layers), [])
        params.update(dim=3, unstack=True)
        self.assertEqual(fold(self.layers), [])
        params["unstack"] = False
        self.layers["c"]["inputs"][:2] = ["@s:out1", "@s:out0"]
        self.assertEqual(fold(self.layers), [])
