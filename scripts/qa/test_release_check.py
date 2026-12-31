import unittest

from release_check import (first_difference, lan_problem, missing_savings, newest_per_version, playback_problem,
                           restless_garrisons, trace, with_person, with_start_spot)


class ReleaseCheckTest(unittest.TestCase):
    def test_takes_the_newest_replay_of_each_version(self):
        names = ["20261220_1_map_v1.6.11_USA_vs_GLA.rep", "20261221_1_map_v1.6.11_USA_vs_GLA.rep",
                 "20261220_1_map_v1.6.9_USA_vs_GLA.rep", "00000000.rep"]
        self.assertEqual(newest_per_version(names), [names[2], names[1]])

    def test_compares_only_what_happened_in_the_match(self):
        first = trace(["Loaded in 3 s", "GX_SOURCE a", "GX_DEATH 1 2", "GX_DEATH 5 3"])
        self.assertIsNone(first_difference(first, trace(["Loaded in 9 s", "GX_DEATH 1 2", "GX_DEATH 5 3"])))
        self.assertIn("line 1", first_difference(first, ["GX_DEATH 1 2", "GX_DEATH 6 3"]))
        self.assertIn("lines", first_difference(first, first[:1]))

    def test_selects_a_start_spot_for_the_first_computer(self):
        self.assertEqual(with_start_spot(b"SC=1;S=CX,-1,3,0,-1:CR,-1,4,1,-1;", 5), b"SC=1;S=CX,-1,3,5,-1:CR,-1,4,-1,-1;")
        with self.assertRaises(ValueError):
            with_start_spot(b"S=HA,0,0,TT,1,2,3,4,5;", 5)

    def test_puts_a_person_on_the_first_seat(self):
        self.assertEqual(with_person(b"SC=1;S=CX,4,13,5,0,NoCheats:CR,-1,7,4,0:X:;"), b"SC=1;S=HPerson,0,0,TT,4,13,5,0,1:CR,-1,7,4,0:X:;")
        with self.assertRaises(ValueError):
            with_person(b"S=HA,0,0,TT,1,2,3,4,5:X:;")

    def test_names_what_the_enemies_of_a_person_did_not_save_for(self):
        lines = ["GX_DEFENSE_VS_AI 3600 5 0 1", "GX_BUILDING_DUE 9000 6 GLAPalace 700", "GX_INCOME_DUE 9900 3 GLABlackMarket 50 0 1"]
        self.assertEqual(missing_savings(lines, ("5", "6")), ["income"])
        self.assertEqual(missing_savings(lines, ("3", "5", "6")), [])
        # Without the person the enemies are only computers.
        self.assertEqual(len(missing_savings(["GX_DEATH 900 2 11 12 5 AmericaCommandCenter", *lines], ("3", "5", "6"))), 3)

    def test_finds_soldiers_going_in_and_out_without_end(self):
        lines = [f"GX_GARRISON_EVADE {frame} 8 149 WoodTower Ranger 1 0" for frame in (100, 130, 160)]
        self.assertEqual(restless_garrisons([*lines, "GX_GARRISON_EVADE 800 8 149 WoodTower Ranger 1 0",
                                             "GX_GARRISON_EVADE 190 8 150 WoodTower Ranger 1 0"]), [])
        self.assertEqual(restless_garrisons([*lines, "GX_GARRISON_EVADE 190 8 149 WoodTower Ranger 1 0"]), ["8 149"])

    def test_finds_the_first_frame_that_differs_on_a_lan(self):
        host = "SYNC frame=30 crc=AA objects=1\nSYNC frame=60 crc=BB objects=1\nSYNC frame=900 crc=CC objects=1\n"
        self.assertIsNone(lan_problem(host, "SYNC frame=30 crc=AA objects=1\n", [0, 0]))
        self.assertIn("frame 60", lan_problem(host, host.replace("BB", "BC").replace("CC", "CD"), [0, 0]))
        self.assertIn("no frame", lan_problem(host, "", [0, 0]))
        self.assertIn("exit codes", lan_problem(host, host, [0, 1]))

    def test_playing_back_commands_must_not_stop(self):
        verified = "[GeneralsX] REPLAY_CRC_VERIFIED comparisons=9\n"
        self.assertIsNone(playback_problem(verified, 0))
        self.assertIn("STOPPED", playback_problem("[AIRecord] STOPPED frame=5\n" + verified, 0))
        self.assertIn("exit code 1", playback_problem("", 1))


if __name__ == "__main__":
    unittest.main()
