import unittest

from nexcomp.curriculum import MSVC_CURRICULUM


class CurriculumTests(unittest.TestCase):
    def test_curriculum_is_nonempty_and_unique(self):
        self.assertGreaterEqual(len(MSVC_CURRICULUM), 15)
        self.assertEqual(len(MSVC_CURRICULUM), len(set(MSVC_CURRICULUM)))

    def test_curriculum_covers_core_formats_and_toolchain(self):
        corpus = " ".join(MSVC_CURRICULUM).lower()
        for term in ("msvc", "pe32", "coff", "link.exe", "lib.exe", "pdb", "/ltcg"):
            with self.subTest(term=term):
                self.assertIn(term, corpus)


if __name__ == "__main__":
    unittest.main()
