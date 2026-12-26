#!/usr/bin/env python3
"""Run the QML examples in check mode and lint their QML against the types they publish.

    python3 qt/examples/qml-check.py build

`--check` loads the headless `Check.qml` rather than the window `Main.qml`, drives
every published shape from QML and quits. Each example must exit 0, print its one
summary line on stdout, and print nothing on stderr: a QML resolution failure
leaves the exit code at 0, so an empty stderr is the assertion that matters. A Qt
built with journald support writes to the journal when stderr is a pipe, so
`QT_FORCE_STDERR_LOGGING` makes it write there. `qmllint` then reads the `.qmltypes`
`qmltyperegistrar` generated from the reflex metatypes document and checks every
name the QML uses against it, which is what proves the metadata rather than the
plumbing. `QMLLINT` in the environment overrides the Qt 6 path it defaults to,
since `qmllint` on `PATH` is Qt 5 on some distributions.

Running the examples is the only place a `QQmlEngine` builds a property cache
over a reflex class. A shape the engine rejects fails object creation without
printing anything, so `run_example` reads the exit code rather than the output.

Not a doctest: the examples need Qt Qml and its tools, which the suite must not
depend on being installed.
"""

import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

QMLLINT = pathlib.Path(os.environ.get("QMLLINT", "/usr/lib/qt6/bin/qmllint"))
HERE = pathlib.Path(__file__).resolve().parent

EXAMPLES = {
    "clock": (
        "Reflex.Clock",
        "span [-5, 10] width 15 shade 2 ticks 10 observed 11 note reflex clock",
    ),
    "outpost": (
        "Reflex.Outpost",
        (
            "deleted when cleared true, by a tower true, by its timer true, "
            "sold on a kill 3 left 0, a mortar ended wave 1, target held true let go true, "
            "paid 5, killed 2 at the gate leaked 1 board 0, over by a hit gold 100, "
            "lost by the last creep true, lost with 2 alive and 0 shells, over in a pulse 0, "
            "over twice 0 alive 0, deleted when over true, "
            "shots deleted 10 renewed 10 played on 10 sold 10 of 10, old creep hit true, "
            "old mortar true, beside an old mortar true, old shell true, old creep true, "
            "beside an old shell true, beside an old creep true, dead target true, "
            "dead when fired at true, "
            "renewed at the end running building lives 20 kills 0 ticking false running won building lives 20 kills 0 ticking false running lost building lives 20 kills 0 ticking false, "
            "played on at the end running building running lives 20 kills 3 ticking false, "
            "sped up at the end running building lives 20 kills 3 ticking false running lost lives 0 kills 0 ticking false, "
            "advanced at the end running lost lives 0 kills 0 ticking false, "
            "killed at the end running lost lives 0 kills 0 ticking false, "
            "boss at 200 slowed false health 596 pulses 0, beside a grunt false true pulses 1, "
            "views 3, wave 1 lives 17 progress 1 empty true, "
            "emptied 3 seen x 729 y 159 column 729 row 159 slowed 6 health 1 added 3 removed 3 miscounted 0, "
            "restarted progress 0, "
            "spawn alive 1 remaining 1 cleared 1 score 0 rating 0 summary 0, health 0.75, "
            "kill alive 1 remaining 0 cleared 1 score 1 rating 1 summary 1, bounty 5 views 1, "
            "leak alive 1 remaining 0 cleared 1 score 1 rating 1 summary 1, progress 1 slowed 8, "
            "same true wave 1 running, silver 300 3 8000, lost true wave 4 lost, "
            "bronze lives 0 alive 6, hit after true 1, chained 1 2 3 4 5 6 7 8 9 10 wave 10 won, "
            "gold kills 124 gold 1000 lives 20 left 0, refused true gold 75, "
            "poor true gold 5 towers 3, defended killed 3 leaked 0 gold 20, "
            "wrong 0 flips 3 affordable true, sold 12 towers 2, "
            "level 1 3000 3 40 10 30 | 2500 2.5 20 15 0, "
            "level 2 4000 4 80 15 52 | 3000 3 40 25 0 told 1, "
            "level 3 5000 5 0 22 88 | 3000 3 40 25 0 told 2 paid 0 gold 165 splashes 52 88, "
            "holds 15 25, shared true, bounty 5, "
            "sold in its shot 1 towers 1 killed 2 leaked 1 phase 0 shells told 0, "
            "selected true false true true null, pulse true 15 true 15 false 0 health 20 20 20, "
            "hit by 5 12 12 15, steps 50 100 pulses 1, still slow true pulses 2, "
            "shell 1000/2000 1600/1500/1.6/1.5 1 20 20 20 landed 0 4 4 20, "
            "without its target killed 2 left 20, wave ended with 1 told 0 left 0, "
            "over with 0 shells, runner missed 12 shells 0, slowed runner hit true, "
            "brute 89 88 82 slowed true 78 at 50 100 187, first last strongest 0 2 1, "
            "spent 15 least 15 towers 2 level 2, spent 15 least 15 towers 2 level 2, "
            "hasty 2 towers gold 35, eager level 2 gold 5, greedy gold 87 eager 3 level 1, "
            "late true gold 57, buildable false false true false true false true, "
            "offers gun true frost true mortar true, gun true frost true mortar false, "
            "poor false true, drawn at 0.1 1 reach 2.5, stages true false true, "
            "false false false, false false true, true false true told 4, "
            "end false true false false late true, broken true games 0 player player, "
            "best 4/90 4/5 3/7 2/60 2/10 told 6 named true, too low 6 problem false, "
            "unnamed player, renewed true true true aimed true kind 1 paused true, speed kept 2, "
            "ticking true then false, over inside 12, "
            "wave 1 leaked 0 told alive 6 remaining 4 cleared 7 progress 4 score 3 rating 3 canAfford 3 summary 5 canBuildHere 5 playing 2 canStart 2 over 2 rangesShown 2, "
            "wave 10 won, "
            "gold gold 370 lives 20 grunts 51 runners 50 brutes 23 towers 8 6 0 told rating 144 summary 164 cleared 258 gold 144, "
            "ticking false true false true restarts 3 speed 2, speed 9 is 4 every 10, "
            "speed -1 is 0 every 0, speed 1 is 1 every 40, over 3 ticking false, "
            "read back true kept true"
        ),
    ),
}


ENVIRONMENT = os.environ | {
    "QT_QPA_PLATFORM": "offscreen",
    "QT_FORCE_STDERR_LOGGING": "1",
    "LC_ALL": "C.UTF-8",
}


def environment(home):
    """The environment of an example that must find nothing of the user's, nor of another run."""
    home.mkdir(parents=True, exist_ok=True)
    kept = {
        key: value for key, value in ENVIRONMENT.items() if not key.startswith("XDG_")
    }
    return kept | {"HOME": str(home)}


def run_example(build, name, expected, home):
    program = build / "qt" / f"reflex-qt-{name}"
    result = subprocess.run(
        [program, "--check"],
        capture_output=True,
        text=True,
        timeout=60,
        env=environment(home),
    )
    problems = []
    if result.returncode != 0:
        problems.append(f"exit code {result.returncode}")
    if result.stderr:
        problems.append(f"stderr: {result.stderr.strip()}")
    if result.stdout.strip() != expected:
        problems.append(f"stdout: {result.stdout.strip()!r}, expected {expected!r}")
    return problems


def run_screenshot(build, name, staging, home):
    """Load the window and have it drawn, for an example that knows ``--screenshot``."""
    if not (HERE / name / "Screenshot.qml").is_file():
        return []
    picture = staging.with_suffix(".png")
    result = subprocess.run(
        [build / "qt" / f"reflex-qt-{name}", "--screenshot", picture],
        capture_output=True,
        text=True,
        timeout=60,
        env=environment(home),
    )
    problems = []
    if result.returncode != 0 or not picture.is_file():
        problems.append(f"screenshot: exit code {result.returncode}")
    if result.stderr:
        problems.append(f"screenshot: stderr: {result.stderr.strip()}")
    return problems


def run_qmllint(build, name, uri, staging):
    module = staging.joinpath(*uri.split("."))
    module.mkdir(parents=True)
    generated = build / "qt" / f"qt.reflex-qt-{name}-types"
    shutil.copy(generated / "qmldir", module)
    for types in generated.glob("*.qmltypes"):
        shutil.copy(types, module)
    for qml in (HERE / name).glob("*.qml"):
        shutil.copy(qml, module)

    result = subprocess.run(
        [QMLLINT, "-I", staging, *sorted(module.glob("*.qml"))],
        capture_output=True,
        text=True,
        timeout=60,
    )
    problems = [line for line in (result.stdout + result.stderr).splitlines() if line]
    if result.returncode != 0 and not problems:
        problems.append(f"qmllint exited {result.returncode} without saying why")
    return problems


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=pathlib.Path, help="the build directory")
    args = parser.parse_args()

    if not QMLLINT.is_file():
        print(f"{QMLLINT} is not there; set QMLLINT to a Qt 6 qmllint", file=sys.stderr)
        return 2

    failed = False
    with tempfile.TemporaryDirectory() as raw:
        staging = pathlib.Path(raw)
        for name, (uri, expected) in EXAMPLES.items():
            problems = []
            home = staging / f"{name}-home"
            try:
                problems += run_example(args.build, name, expected, home)
                problems += run_screenshot(args.build, name, staging / name, home)
                problems += run_qmllint(args.build, name, uri, staging / name)
            except subprocess.TimeoutExpired as expired:
                program = pathlib.Path(expired.cmd[0]).name
                problems.append(f"{program} did not end within {expired.timeout} s")
            failed = failed or bool(problems)
            print(f"=== {name} ===")
            print("\n".join(problems) if problems else "clean")

    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
