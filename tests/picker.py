"""Exercise the file picker protocol with temporary paths only."""

import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location("picker", Path(__file__).resolve().parents[1] / "prototype/choose.py")
picker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(picker)


class Picker(unittest.TestCase):
    def setUp(self):
        session = tempfile.TemporaryDirectory()
        self.addCleanup(session.cleanup)
        self.root = Path(session.name)
        self.share = self.root / "share"
        self.share.mkdir()
        self.doc = self.root / "Łódź 2026.docx"
        self.doc.write_bytes(b"fixture")

    def test_isolated_copy(self):
        picker.stage(self.doc, self.share)
        copy = self.share / self.doc.name
        self.assertEqual(copy.read_bytes(), self.doc.read_bytes())
        self.assertFalse(copy.samefile(self.doc))
        picture = self.root / "Zdjęcie.JPG"
        picture.write_bytes(b"image")
        picker.stage(picture, self.share, image=True)
        self.assertEqual(list(self.share.iterdir()), [self.share / "image.jpg"])
        self.assertEqual(self.doc.read_bytes(), b"fixture")

    def test_invalid_input(self):
        for path in ["https://example.invalid/test.docx", "report.xlsx", self.root / "sample.exe"]:
            with self.assertRaises(ValueError):
                picker.stage(path, self.share)

    def test_kde_pick_and_cancel(self):
        with patch.object(picker.subprocess, "run") as run:
            run.return_value.returncode = 1
            self.assertEqual(picker.choose(self.share, b"MZ-OPEN\n"), b"N")
            run.return_value.returncode = 0
            run.return_value.stdout = (str(self.doc) + "\n").encode()
            self.assertEqual(picker.choose(self.share, b"MZ-OPEN\n"), b"Y")
            self.assertEqual((self.share / self.doc.name).read_bytes(), b"fixture")


if __name__ == "__main__":
    unittest.main()
