"""Plays the features a release must not break. Needs the original Zero Hour files, so it runs on a PC, not on GitHub.

python scripts/qa/release_check.py --exe <GeneralsXZH.exe> --asset-path <ZH> --out <empty dir>
       [--released-exe <GeneralsXZH.exe of the last release>] [--replays <dir>] [--only no-rush save ...]

no-rush   A computer hijacker takes vehicles inside an enemy base, but not while No Rush protects the base.
bases     Both players get their base, even if one selected a start spot that the map doesn't have.
repeat    The same match of six computers, played twice, goes the same way, and the Rush AIs keep their Command Center.
person    Against a person the computers save for defenses, also outside the base, the building behind their income, and that income.
workers   While Humvees shoot the workers at a supply stash, the computer trains and sends no more of them there.
site      When tanks shoot at a building under construction, the computer cancels it for its full price.
capture   When a soldier captures a building, the computer sells it before he is done, but not while a Microwave Tank switches it off.
microwave A Microwave Tank switches off an enemy building, so a soldier captures it before its computer sells it.
bunker    A computer puts a soldier into its new bunker, and more when tanks come near.
garrison  Soldiers that a Toxin Tractor drives out of a building leave and enter it no faster than people do.
losses    A builder sent away stops building. The computer sells a supply center without supplies, gets a lost War
          Factory back with what it needs, puts a new supply center only at supplies it can hold, and builds elsewhere
          once its base has fallen.
save      Two players on a LAN save their match. The host continues it with a guest who doesn't have the save,
          and both PCs compute the same.
commands  A LAN match with a computer player plays back from what that player did, and so does an old match after adding
          that to it.
recorded  The matches in bench/recorded play back as recorded, whatever the last release did with them. One contains what
          its computer players did, so later versions must keep reading that.
replays   The newest recorded match of each version plays back as recorded. Some old ones don't in the last release
          either: with --released-exe only a match that got worse fails.

The games have no window, run one after another and keep their files in --out, away from the player's folder.
"""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys
import time

from ai_match import current_rules
from run_ai_suite import run_case, synthetic
from run_ai_1v1 import completion, expected_frame

HERE = Path(__file__).resolve().parent
RECORDED = HERE / "bench/recorded"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
SAVE = "releasecheck.sav"
COMPUTER_COMMANDS = b"COMC"  # ReplayRecords.h
MAP = "maps/tournament desert/tournament desert.map"


def newest_per_version(names):
    """The newest replay of each version; the names start with the date and contain the version."""
    newest = {}
    for name in sorted(names):
        version = re.search(r"_v(\d+(?:\.\d+)+)_", name)
        if version:
            newest[tuple(map(int, version.group(1).split(".")))] = name
    return [newest[version] for version in sorted(newest)]


def trace(lines):
    """What happened in the match, without start-up messages and timings."""
    return [line for line in lines if line.startswith("GX_") and not line.startswith("GX_SOURCE")]


def first_difference(first, second):
    for number, (a, b) in enumerate(zip(first, second)):
        if a != b:
            return f"line {number}: {a.strip()} / {b.strip()}"
    return None if len(first) == len(second) else f"{len(first)} / {len(second)} lines"


def with_start_spot(data, spot):
    """Selects a start spot for the first computer in the header and random ones for the others."""
    seats = re.search(rb"(?<![A-Z])S=(C[A-Z][^;]*);", data)
    if not seats:
        raise ValueError("The first seat is no computer")
    changed = []
    for number, seat in enumerate(seats.group(1).split(b":")):
        fields = seat.split(b",")
        if len(fields) >= 5:
            fields[3] = b"%d" % (-1 if number else spot)
        changed.append(b",".join(fields))
    return data[:seats.start(1)] + b":".join(changed) + data[seats.end(1):]


def with_person(data):
    """Puts a person who does nothing on the first seat, on the side of the computer that had it."""
    data, count = re.subn(rb"(?<![A-Z])S=C[A-Z],([^:;]*?)(,NoCheats)?:", rb"S=HPerson,0,0,TT,\1,1:", data, count=1)
    if count != 1:
        raise ValueError("The first seat is no computer")
    return data


def missing_savings(lines, players):
    """What none of these players saved for before the person on the first seat was gone."""
    gone = max((number for number, line in enumerate(lines) if re.match(r"GX_DEATH \d+ 2 ", line)), default=len(lines))
    lines = lines[:gone]
    lines = [line for line in lines if line.split()[2:3] and line.split()[2] in players]
    signs = {"defenses": r"GX_DEFENSE_VS_AI ", "the building behind their income": r"GX_BUILDING_DUE .*(StrategyCenter|Palace|PropagandaCenter) ",
             "defenses at supplies outside the base": r"GX_EXPANSION_DEFENSE ",
             "income": r"GX_(INCOME_DUE|BUILDING_DUE .*(DropZone|BlackMarket|InternetCenter)) "}
    return [name for name, sign in signs.items() if not any(re.match(sign, line) for line in lines)]


def checksums(text):
    return dict(re.findall(r"SYNC frame=(\d+) crc=([0-9A-F]+)", text))


def lan_problem(host, guest, codes):
    """Why a LAN match of two players failed, or None."""
    if any(codes):
        return f"exit codes {codes}"
    ours, theirs = checksums(host), checksums(guest)
    common = ours.keys() & theirs.keys()
    if not common:
        return "the players have no frame in common"
    different = sorted((int(frame) for frame in common if ours[frame] != theirs[frame]))
    return f"different from frame {different[0]}" if different else None


def playback_problem(text, code):
    """Why a match didn't play back as recorded, or None."""
    stopped = next((line for line in text.splitlines() if line.startswith("[AIRecord]")), None)
    if stopped:
        return stopped
    return None if code == 0 and "REPLAY_CRC_VERIFIED" in text else f"differs from the recording, exit code {code}"


class Check:
    def __init__(self, args):
        self.exe = args.exe.resolve()
        self.released = args.released_exe.resolve() if args.released_exe else None
        self.assets = args.asset_path.resolve()
        self.out = args.out.resolve()
        self.replay_dir = args.replays
        self.timeout = args.timeout

    def env(self, folder):
        data = self.out / folder
        data.mkdir(parents=True, exist_ok=True)
        return {**os.environ, "GX_USER_DATA_DIR": str(data)}

    def focused(self, name, *options, scenario="hijack-base", frames=88 + 1800 * 4 + 10):
        with (self.out / f"{name}.txt").open("w", encoding="utf8") as output:
            return subprocess.run([sys.executable, str(HERE / "run_ai_focused.py"), scenario, "--exe", str(self.exe),
                                   "--asset-path", str(self.assets), "--out", str(self.out / name),
                                   "--rules", str(current_rules()), "--frames", str(frames), *options],
                                  stdout=output, stderr=subprocess.STDOUT, env=self.env("user"), check=False).returncode == 0

    def no_rush(self):
        if not self.focused("no-rush-off", "--min-capture-rate", "0.25"):
            return "without No Rush the hijacker takes nothing, so this check proves nothing"
        if not self.focused("no-rush-on", "--no-rush", "20", "--max-captures", "0"):
            return "a vehicle in a protected base was hijacked"
        return None

    def play(self, name, data):
        """Plays a match of computers; returns its trace and the problem, if any."""
        replay = self.out / f"{name}.rep"
        replay.write_bytes(data)
        log = self.out / f"{name}.log"
        with log.open("w", encoding="utf8") as output:
            run = subprocess.run([str(self.exe), "-headless", "-aiTrace", "-aiTraceDamage", "-assetPath", str(self.assets),
                                  "-replay", str(replay)], cwd=self.exe.parent, stdout=output, stderr=subprocess.STDOUT,
                                 timeout=self.timeout, creationflags=NO_WINDOW, env=self.env("user"), check=False)
        lines = log.read_text(encoding="utf8", errors="replace").splitlines()
        complete, last = completion(lines, expected_frame(data), run.returncode)
        return trace(lines), None if complete else f"{name} ended at frame {last} with exit code {run.returncode}"

    def bases(self):
        data = synthetic((HERE / "bench/1v1/tournament-desert-gla-usa.rep").read_bytes(), current_rules(), 900)
        lines, problem = self.play("bases", with_start_spot(data, 5))
        centers = sum(line.startswith("GX_BUILT 0 ") and "CommandCenter" in line for line in lines)
        return problem or (None if centers == 2 else f"{centers} of 2 players have a Command Center")

    def repeat(self):
        data = synthetic((HERE / "bench/hostile-dawn-3v3.rep").read_bytes(), current_rules(), 9000)
        matches = []
        for number in (1, 2):
            lines, problem = self.play(f"repeat{number}", data)
            if problem:
                return problem
            matches.append(lines)
        refused = next((line for line in matches[0] if line.startswith("GX_REFUSED ")), None)
        if refused:
            return f"a computer orders a missile or drone: {refused}"
        # The Rush AIs of this match are USA and China.
        sold = next((line for line in matches[0] if line.startswith("GX_RUSH_SELLS ")), None)
        return f"a Rush AI can't replace lost builders: {sold}" if sold else first_difference(*matches)

    def person(self):
        data = with_person(synthetic((HERE / "bench/hostile-dawn-3v3.rep").read_bytes(), current_rules(), 21600))
        lines, problem = self.play("person", data)
        # The person's enemies: the allies face only computers.
        missing = missing_savings(lines, ("5", "6", "7"))
        return problem or (f"no computer saved for {' or '.join(missing)}" if missing else None)

    def workers(self):
        # Before the fix 11 and 14.
        for seed in (11, 23):
            if not self.focused(f"workers-{seed}", "--seed", str(seed), "--max-workers-lost", "6", scenario="workers", frames=7300):
                return f"too many workers went to a supply stash under fire, see workers-{seed}.txt"
        return None

    def site(self):
        return None if self.focused("site", "--require-success", scenario="site", frames=7300) else "a building under fire was not cancelled, see site.txt"

    def capture(self):
        if not self.focused("capture", "--require-success", scenario="capture", frames=4400):
            return "a building was captured instead of sold, see capture.txt"
        return None if self.focused("capture-microwaved", "--require-success", scenario="capture-microwaved", frames=4400) else "a microwaved building was sold, see capture-microwaved.txt"

    def microwave(self):
        return None if self.focused("microwave", "--require-success", "--fixture", str(HERE / "bench/1v1/tournament-desert-gla-usa.rep"), scenario="microwave-capture", frames=5800) else "the building was not captured, see microwave.txt"

    def bunker(self):
        return None if self.focused("bunker", "--require-success", "--fixture", str(HERE / "bench/1v1/tournament-desert-gla-china.rep"), scenario="bunker", frames=7050) else "a bunker stayed empty or nearly empty, see bunker.txt"

    def garrison(self):
        return None if self.focused("garrison", "--require-success", "--fixture", str(HERE / "bench/1v1/tournament-desert-gla-china.rep"), scenario="garrison", frames=4900) else "soldiers popped in and out of a building, see garrison.txt"

    def losses(self):
        return None if self.focused("losses", "--require-success", "--fixture", str(HERE / "bench/tournament-island/tournament-island-gla-china-adjacent.rep"), scenario="lost-buildings", frames=17900) else "the computer handled its losses badly, see losses.txt"

    def lan_match(self, name, map_name, frames, guest_folder, *options, extra_env=None):
        # Addresses that never leave this PC.
        addresses = ("127.0.0.1", "127.0.0.2")
        players = []
        for player, address, folder in (("Host", addresses[0], "host"), ("Guest", addresses[1], guest_folder)):
            log = (self.out / f"{name}-{player.lower()}.log").open("w+", encoding="utf8", errors="replace")
            command = [str(self.exe), "-headless", "-assetPath", str(self.assets), "-syncTestLobby", f"{player}@{address}",
                       addresses[0], map_name, str(frames), *options]
            players.append((subprocess.Popen(command, cwd=self.exe.parent, stdout=log, stderr=subprocess.STDOUT,
                                             creationflags=NO_WINDOW, env={**self.env(folder), **(extra_env or {})}), log))
        codes, texts = [], []
        for process, log in players:
            try:
                codes.append(process.wait(self.timeout))
            except subprocess.TimeoutExpired:
                process.kill()
                codes.append("timeout")
            log.seek(0)
            texts.append(log.read())
            log.close()
        return lan_problem(*texts, codes)

    def save(self):
        problem = self.lan_match("save", MAP, 1800, "guest", "-syncTestSave", "1200", SAVE)
        if problem:
            return f"first match: {problem}"
        problem = self.lan_match("continue", SAVE, 1200, "new-guest")
        return f"continued match: {problem}" if problem else None

    def play_recorded(self, replay, *options):
        """The problem when playing back a match, if any."""
        log = self.out / f"{replay.stem}{''.join(options)}.log"
        with log.open("w", encoding="utf8") as output:
            run = subprocess.run([str(self.exe), "-headless", "-assetPath", str(self.assets), *options, "-replay", str(replay)],
                                 cwd=self.exe.parent, stdout=output, stderr=subprocess.STDOUT, timeout=self.timeout,
                                 creationflags=NO_WINDOW, env=self.env("user"), check=False)
        return playback_problem(log.read_text(encoding="utf8", errors="replace"), run.returncode)

    def commands(self):
        problem = self.lan_match("commands", MAP, 5400, "guest", extra_env={"GX_RECORD_COMPUTERS": "1"})
        if problem:
            return f"LAN match: {problem}"
        replays = sorted((self.out / "host/Replays").glob("*.rep"), key=lambda path: path.stat().st_mtime)
        if not replays:
            return "the LAN match left no replay"
        lan = self.out / "commands-lan.rep"
        lan.write_bytes(replays[-1].read_bytes())
        if COMPUTER_COMMANDS not in lan.read_bytes():
            return "the replay of the LAN match doesn't contain what the computer player did"
        problem = self.play_recorded(lan)
        if problem:
            return f"replay of the LAN match: {problem}"
        old = self.out / "commands-old.rep"
        old.write_bytes((RECORDED / "1.6.22-iron-dragon.rep").read_bytes())
        problem = self.play_recorded(old, "-addComputerCommands") or self.play_recorded(self.out / "commands-old-ai.rep")
        return f"old match: {problem}" if problem else None

    def recorded(self):
        replays = sorted(RECORDED.glob("*.rep"))
        if not replays:
            return f"no matches in {RECORDED}"
        differ = [replay.stem for replay in replays if self.play_recorded(replay)]
        return f"{', '.join(differ)} differ from the recording" if differ else None

    def replays(self):
        names = newest_per_version(path.name for path in self.replay_dir.glob("*.rep")) if self.replay_dir else []
        if not names:
            return "no recorded matches found, use --replays"
        worse = []
        for name in names:
            replay = self.out / name
            replay.write_bytes((self.replay_dir / name).read_bytes())
            results = [run_case(self.exe, self.assets, replay, self.out / f"{replay.stem}-new", False, self.timeout, True,
                                self.env("user"))["complete"]]
            if not results[0] and self.released:
                results.append(run_case(self.released, self.assets, replay, self.out / f"{replay.stem}-released", False,
                                        self.timeout, True, self.env("user"))["complete"])
            known = results == [False, False]
            print(f"   {name}: {'ok' if results[0] else 'differs in the last release too' if known else 'DIFFERS'}", flush=True)
            if not results[0] and not known:
                worse.append(name)
        return f"{len(worse)} of {len(names)} differ from the recording" if worse else None


CHECKS = {"no-rush": Check.no_rush, "bases": Check.bases, "repeat": Check.repeat, "person": Check.person, "workers": Check.workers, "site": Check.site, "capture": Check.capture, "microwave": Check.microwave, "bunker": Check.bunker, "garrison": Check.garrison, "losses": Check.losses, "save": Check.save,
          "commands": Check.commands, "recorded": Check.recorded, "replays": Check.replays}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--exe", required=True, type=Path, help="In a folder with the DLLs and .big files of a release")
    parser.add_argument("--released-exe", type=Path)
    parser.add_argument("--asset-path", required=True, type=Path)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--replays", type=Path,
                        default=Path.home() / "Documents/Command and Conquer Generals Zero Hour Data/Replays")
    parser.add_argument("--timeout", type=int, default=1800, help="Seconds per match")
    parser.add_argument("--only", nargs="+", choices=CHECKS, default=list(CHECKS))
    args = parser.parse_args()
    if args.out.exists() and any(args.out.iterdir()):
        parser.error("Use an empty output directory")
    for exe in filter(None, (args.exe, args.released_exe)):
        # Without them the computers play differently, and no recording matches.
        if not (exe.parent / "Data/Scripts/SkirmishScripts.scb").exists():
            parser.error(f"Copy the Data/Scripts folder of Zero Hour next to {exe}")
    args.out.mkdir(parents=True, exist_ok=True)
    check = Check(args)
    failed = False
    for name in args.only:
        start = time.monotonic()
        try:
            problem = CHECKS[name](check)
        except subprocess.TimeoutExpired:
            problem = "a match took too long"
        failed |= problem is not None
        print(f"{'FAIL' if problem else 'PASS'} {name} ({time.monotonic() - start:.0f}s){': ' + problem if problem else ''}", flush=True)
    return int(failed)


if __name__ == "__main__":
    sys.exit(main())
