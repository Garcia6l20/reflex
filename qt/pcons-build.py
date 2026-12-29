import subprocess

from pcons import add_subdirectory, context

from reflex_build.config import build_programs, build_testing, qt_allow_untested
from reflex_build.qt import add_metatypes, qml_module, use_qt

project = context.current_project
env = project.default_environment

qt = use_qt(project, env, ["Core"])

if qt is None:
    print("-- reflex.qt skipped: Qt 6 not found")
else:
    qt_lib = project.HeaderOnlyLibrary("reflex.qt", include_dirs=["include"])
    if qt_allow_untested:
        qt_lib.public.defines.append("REFLEX_QT_ALLOW_UNTESTED_QT")
    qt_lib.public.link_libs.extend(
        [
            project.get_target("reflex.core"),
            project.get_target("reflex.serde"),
            qt.Core,
        ]
    )

    if build_testing:
        add_subdirectory("tests")

    if build_programs:
        example_env = env.clone()
        example_env.cxx.modules = False

        @project.cli_group()
        def qt_example():
            """Reflex Qt examples"""

        qt_widgets = use_qt(project, example_env, ["Widgets"])
        if qt_widgets is None:
            print("-- reflex.qt examples skipped: Qt 6 Widgets not found")
        else:
            example = project.QtProgram(
                "reflex-qt-widgets",
                example_env,
                sources=["examples/widgets/main.cpp"],
                link=[qt_widgets.Widgets, qt_lib],
            )
            print(f"-- Example added: {example.name}")

            qt_example.depends(example)

            @qt_example.command()
            def widgets():
                """Run the widgets example"""
                subprocess.run([str(example.output_nodes[0].path)], check=True)

        qt_qml = use_qt(project, example_env, ["Qml", "Quick"])
        if qt_qml is None:
            print("-- reflex.qt QML examples skipped: Qt 6 Qml or Quick not found")
        else:
            from_root = project.current_dir.relative_to(project.root_dir)

            def qml_example(name, uri, *, sources, qml_files):
                here = f"examples/{name}"
                metatypes, exporter = add_metatypes(
                    f"reflex-qt-{name}",
                    [f"{here}/module.cpp"],
                    env=example_env,
                    link=[qt_qml.Qml],
                    include_roots=["examples"],
                )

                types = qml_module(
                    f"reflex-qt-{name}-types",
                    example_env,
                    uri=uri,
                    qml_files=[f"{from_root}/{here}/{f}" for f in qml_files],
                    metatypes=metatypes,
                    link=[qt_qml.Qml, qt_lib],
                )
                types.depends(exporter)
                types.private.include_dirs.append("examples")

                app = project.QtProgram(
                    f"reflex-qt-{name}",
                    example_env,
                    sources=[f"{here}/{s}" for s in sources],
                    link=[qt_qml.Qml, qt_qml.Quick, qt_lib],
                )
                app.private.include_dirs.append("examples")
                app.link(types)
                print(f"-- Example added: {app.name}")

                qt_example.depends(app)
                return app

            clock_app = qml_example(
                "clock",
                "Reflex.Clock",
                sources=["main.cpp"],
                qml_files=["Main.qml", "Check.qml"],
            )

            @qt_example.command()
            def clock():
                """Run the QML clock example"""
                subprocess.run([str(clock_app.output_nodes[0].path)], check=True)

            outpost_app = qml_example(
                "outpost",
                "Reflex.Outpost",
                sources=["main.cpp"],
                qml_files=[
                    "Main.qml",
                    "Board.qml",
                    "Caption.qml",
                    "HighScores.qml",
                    "Hud.qml",
                    "MapPicker.qml",
                    "NextWave.qml",
                    "PushButton.qml",
                    "Shop.qml",
                    "TowerPanel.qml",
                    "Check.qml",
                    "CheckScores.qml",
                    "Screenshot.qml",
                ],
            )

            @qt_example.command()
            def outpost():
                """Run the tower defense example"""
                subprocess.run([str(outpost_app.output_nodes[0].path)], check=True)
