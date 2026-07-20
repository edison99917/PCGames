import unittest

from update_sheet import build_values, quote_sheet_title


class TestBuildValues(unittest.TestCase):
    def test_builds_header_rows_and_total(self):
        report = {
            "driveLabel": "Games",
            "totalSizeBytes": 3000,
            "totalSizeGB": 0.0000028,
            "rows": [
                {"name": "Doom", "sizeBytes": 1000, "sizeGB": 0.0000009, "lastModified": "2026-07-01"},
                {"name": "Quake", "sizeBytes": 2000, "sizeGB": 0.0000019, "lastModified": "2026-07-02"},
            ],
        }

        values = build_values(report)

        self.assertEqual(
            values[0],
            ["Directory Name", "Size (bytes)", "Size (GB)", "Last Modified Date"],
        )
        self.assertEqual(values[1], ["Doom", 1000, 0.0000009, "2026-07-01"])
        self.assertEqual(values[2], ["Quake", 2000, 0.0000019, "2026-07-02"])
        self.assertEqual(values[3], ["TOTAL", 3000, 0.0000028, ""])


class TestQuoteSheetTitle(unittest.TestCase):
    def test_escapes_single_quote(self):
        self.assertEqual(quote_sheet_title("It's a drive"), "It''s a drive")

    def test_leaves_plain_title_unchanged(self):
        self.assertEqual(quote_sheet_title("Games"), "Games")


if __name__ == "__main__":
    unittest.main()
