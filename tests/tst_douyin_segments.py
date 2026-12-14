import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src" / "core"))
from douyin_segments import Failed, Track, identify, segment_index


def header(version=0, entry_size=100):
    # 两个一秒分段。CDN 末尾另有不参与播放的索引。
    entries = struct.pack(">III", entry_size, 1000, 0) * 2
    fields = struct.pack(">III", version << 24, 1, 1000)
    fields += bytes(16 if version else 8) + struct.pack(">I", 2) + entries
    return b"\x00\x00\x00\x08ftyp" + struct.pack(">I4s", len(fields)+8, b"sidx") + fields


class SegmentTest(unittest.TestCase):
    def test_index_requires_every_declared_fragment_but_not_trailer(self):
        for version in (0, 1):
            h = header(version)
            size = len(h) + 200
            self.assertEqual(segment_index(h, size + 488, 2), size)
            self.assertIsNone(segment_index(h, size - 1, 2))
            self.assertIsNone(segment_index(h, size, 6))
            self.assertIsNone(segment_index(h[:-1], size, 2))
        self.assertIsNone(segment_index(header(entry_size=2**31), 2**34, 2))
        self.assertIsNone(segment_index(header() + b"pssh", 500, 2))

    def test_out_of_order_duplicates_and_missing_bytes(self):
        with tempfile.TemporaryDirectory() as root:
            t = Track(Path(root) / "video.part")
            t.required = 12
            t.put(8, b"ijkl")
            t.put(0, b"abcd")
            t.put(1, b"bcd")
            self.assertEqual(t.received(), 8)
            self.assertFalse(t.complete())
            with self.assertRaises(Failed):
                t.put(2, b"error")
            t.put(3, b"defghi")
            self.assertTrue(t.complete())
            self.assertEqual(t.received(), 12)
            self.assertEqual(t.path.read_bytes(), b"abcdefghijkl")

    def test_preloaded_neighbour_is_not_part_of_the_target(self):
        url = "https://a.douyinvod.com/prefix/time/media/path/target"
        video = {"bit_rate": [{"play_addr": {"data_size": 10, "url_list": [url]}}],
                 "bit_rate_audio": [{"audio_meta": {"file_hash": "hash", "size": 8}}]}
        self.assertEqual(identify(video, url.replace("prefix", "new"), 10, "")[0], "video")
        self.assertIsNone(identify(video, url.replace("target", "other"), 10, "")[0])
        self.assertIsNone(identify(video, url, 11, "")[0])
        self.assertEqual(identify(video, url, 8, "hash")[0], "audio")
        self.assertIsNone(identify(video, url, 8, "other")[0])


if __name__ == "__main__":
    unittest.main()
