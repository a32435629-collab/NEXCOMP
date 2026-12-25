import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from nexcomp import db


class DatabaseTests(unittest.TestCase):
    def test_save_and_search(self):
        with tempfile.TemporaryDirectory() as tmp:
            with patch.dict("os.environ", {"NEXCOMP_DB": str(Path(tmp) / "test.db")}):
                conn = db.connect()
                body = ("MSVC linker combines COFF object files and libraries. " * 20)
                self.assertTrue(db.save_document(conn, "https://example.com/a", "MSVC linker", body))
                self.assertFalse(db.save_document(conn, "https://example.com/a", "MSVC linker", body))
                results = db.search_documents(conn, "MSVC linker")
                self.assertEqual(len(results), 1)
                self.assertIn("example.com", results[0]["url"])
                conn.close()


if __name__ == "__main__":
    unittest.main()
