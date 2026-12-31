import struct
import unittest

from ai_match import ai_seats, compare, current_rules, make_replay, summarize, with_rules, without_cheats


class SummaryTest(unittest.TestCase):
    def test_counts_kills_by_the_killer_and_not_self_inflicted_deaths(self):
        losses, kills, events = summarize([
            "GX_DEATH 100 3 501 777 5 Tank_ChinaTankGattling",
            "GX_DEATH 120 5 502 502 5 Slth_GLAInfantryRebel",
            "GX_DEATH 130 5 503 0 -1 Slth_GLAInfantryRebel",
            "GX_RAID 140 5 600 501 3 AirF_AmericaJetRaptor",
            "noise",
            "GX_FLIGHT [DeepCRC] frame=53450",
        ])
        self.assertEqual(losses, {"3": 1, "5": 2})
        self.assertEqual(kills, {"5": 1})
        self.assertEqual(events, {"GX_RAID": {"5": 1}})


class CompareTest(unittest.TestCase):
    def test_shows_the_change_against_the_baseline_by_column_name(self):
        lines = compare(["lost", "GX_RAID"], {"3": [10, 4], "5": [2, 0]},
                        ["GX_RAID", "lost"], {"3": [1, 12]})

        self.assertEqual(lines, ["player\tlost\tGX_RAID", "3\t10 (-2)\t4 (+3)", "5\t2\t0"])


class WithoutCheatsTest(unittest.TestCase):
    def test_marks_the_seats_of_the_given_players(self):
        data = b"GX=239;S=CX,4,-1,-1,-1:CR,-1,-1,-1,-1:CX,1,2,3,0:X:;SD=1;"

        self.assertEqual(without_cheats(data, [3, 4]),
                         b"GX=239;S=CX,4,-1,-1,-1:CR,-1,-1,-1,-1,NoCheats:CX,1,2,3,0,NoCheats:X:;SD=1;")

    def test_refuses_seats_that_are_not_maverick_or_rush(self):
        data = b"GX=239;S=CH,4,-1,-1,-1:X:;SD=1;"

        for players in ([2], [3], [9]):
            with self.assertRaises(ValueError):
                without_cheats(data, players)


class ReplayTest(unittest.TestCase):
    # Type, player, one argument type (integer, one of them) and the checksum.
    CHECKSUM = struct.pack("<IiBBBI", 0x447, 2, 1, 0, 1, 0xC0FFEE)
    # Difficulty, game mode, rank points and frame rate come before the first order.
    REST = struct.pack("<iiii", 1, 1, 0, 0)

    def test_keeps_the_header_and_moves_the_checksums_to_the_end(self):
        record = self.CHECKSUM
        header = b"head GX=172;M=03maps/a;MC=1;MS=2;S=HMe,0,0,TT,4,-2,-1,-1,1:CX,-1,7,1,0:;\0" + b"0\0" + self.REST
        human = header + struct.pack("<I", 31) + record + struct.pack("<I", 900) + record

        replay = make_replay(human, 5000, "maps/b", "AB", 7, "HMe,0,0,TT,4,-2,-1,-1,1:CR,-1,7,1,0:")

        self.assertEqual(replay, b"head GX=172;M=07maps/b;MC=AB;MS=7;S=HMe,0,0,TT,4,-2,-1,-1,1:CR,-1,7,1,0:;\0"
                         + b"0\0" + self.REST + struct.pack("<I", 4990) + record + struct.pack("<I", 5000) + record)

    def test_maverick_takes_over_a_playing_human_and_nobody_is_local(self):
        header = b"GX=172;M=03maps/a;S=HMe,0,0,TT,4,13,5,0,1:CR,-1,7,4,0:X:;\0" + b"0\0" + self.REST

        replay = make_replay(header + struct.pack("<I", 31) + self.CHECKSUM, 900)

        self.assertEqual(replay, b"GX=172;M=03maps/a;S=CX,4,13,5,0:CR,-1,7,4,0:X:;\0-1\0" + self.REST
                         + struct.pack("<I", 890) + self.CHECKSUM + struct.pack("<I", 900) + self.CHECKSUM)

    def test_drops_the_orders_before_the_first_checksum_even_one_that_looks_like_it(self):
        # A move order whose location happens to hold the checksum's type: a byte search took it for a checksum.
        order = struct.pack("<IiBBB", 1001, 2, 1, 6, 1) + struct.pack("<Iff", 0x447, 1.0, 2.0)
        header = b"GX=172;M=03maps/a;S=HMe,0,0,TT,4,13,5,0,1:X:;\0" + b"0\0" + self.REST

        replay = make_replay(header + struct.pack("<I", 40) + order + struct.pack("<I", 555) + self.CHECKSUM, 900)

        self.assertEqual(replay, b"GX=172;M=03maps/a;S=CX,4,13,5,0:X:;\0-1\0" + self.REST
                         + struct.pack("<I", 890) + self.CHECKSUM + struct.pack("<I", 900) + self.CHECKSUM)

    def test_an_observer_stays_human(self):
        options, humans = ai_seats(b"S=HMe,0,0,TT,4,-2,-1,-1,1:CX,-1,7,1,0:;")

        self.assertEqual((options, humans), (b"S=HMe,0,0,TT,4,-2,-1,-1,1:CX,-1,7,1,0:;", 1))


class RulesTest(unittest.TestCase):
    def test_the_bench_plays_by_the_given_rules(self):
        self.assertEqual(with_rules(b"\x05\0GX=172;M=03maps/a;S=0;\0GX=9;", 173),
                         b"\x05\0GX=173;M=03maps/a;S=0;\0GX=9;")
        self.assertEqual(with_rules(b"\x05\0GX=172;M=03maps/a;S=0;\0", 333), b"\x05\0TW=333;M=03maps/a;S=0;\0")

    def test_reads_the_newest_rules_from_the_enum(self):
        self.assertGreaterEqual(current_rules(), 172)


if __name__ == "__main__":
    unittest.main()
