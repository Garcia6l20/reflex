import platform
import subprocess
from pathlib import Path
from xml.sax.saxutils import escape

import pcons
from pcons import PathToken, context
from pcons.toolchains.qt import find_qt
from pcons.toolchains.qt.finder import QtPackage, qt_install

from reflex_build.config import build_dir

_patched = set()


def use_qt(project, env, modules, *, required=False):
    """Find Qt and apply the two workarounds this toolchain needs.

    Qt 6.11 headers trip ``-Wsfinae-incomplete`` on GCC 16, which ``-Werror``
    turns fatal. It reproduces with ``<string>`` plus ``<QtCore/qmetatype.h>``
    alone, so moving Qt's include directories to ``system_include_dirs`` is the
    only lever short of dropping the warning repository-wide.

    This Qt is built ``-reduce-relocations``: without ``-fPIC`` the link fails
    with a copy relocation against the non-copyable protected symbol
    ``QByteArray::_empty``.

    Returns what ``find_qt`` returns, ``None`` included.
    """
    qt = find_qt(project, env, modules=modules, required=required)
    if qt is None:
        return None
    for name, module in qt.modules.items():
        if name in _patched:
            continue
        _patched.add(name)
        module.public.system_include_dirs.extend(module.public.include_dirs)
        module.public.include_dirs.clear()
        module.public.compile_flags.append("-fPIC")
    return qt


def add_metatypes(name, sources, *, env=None, link=(), include_roots=()):
    """Declare the metatypes exporter for a REFLEX_QT_MODULE translation unit.

    ``sources`` is the TU holding the module body, whose ``main`` returns
    ``reflex::qt::moc::export_main<module>(argc, argv)``. It is built as a
    program, run once, and its JSON document is what
    ``QtQmlModule(metatypes=[...])`` consumes.

    ``include_roots`` are the exporter's include directories, and the ones it
    spells ``inputFile`` relative to. Pass the same ones the QML module
    compiles the generated registration with: without them
    the generated registration carries the absolute header path of the machine
    that built it. A relative root is taken from the build script's directory,
    as pcons takes ``include_dirs``.

    ``-C`` is the directory the compiler ran in. ninja compiles with relative
    paths, so that is what ``std::source_location`` records and what the
    exporter needs to complete them; it refuses to guess it from its own
    working directory.

    A published namespace needs a variable that reflection cannot declare. The
    exporter writes it to a header next to the document, which names that header.

    Returns the document's path and the command target that writes it.
    """
    project = context.current_project
    env = env or project.default_environment

    exporter = project.Program(f"{name}-export", env, sources=list(sources))
    exporter.private.link_libs.append(project.get_target("reflex.qt"))
    exporter.private.link_libs.extend(link)
    exporter.private.include_dirs.extend(include_roots)

    output = project.build_dir / "qt.metatypes" / f"{name}.json"
    roots = [Path(r) for r in include_roots]
    flags = [
        token
        for root in roots
        for token in (
            "-I",
            str(root if root.is_absolute() else project.current_dir / root),
        )
    ]

    run = "" if platform.system() == "Windows" else "./"
    command = env.Command(
        target=[output, output.with_name(f"{name}-namespaces.hpp")],
        source=[exporter],
        command=[
            f"{run}${{SOURCES[0]}}",
            "${TARGETS[0]}",
            "-N",
            "${TARGETS[1]}",
            "-C",
            str(build_dir),
            *flags,
        ],
        name=f"{name}-metatypes",
        write_if_different=True,
    )
    return output, command


def _write_if_changed(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text(encoding="utf-8") != content:
        path.write_text(content, encoding="utf-8")


def _qrc_document(prefix, entries):
    lines = ["<RCC>", f'    <qresource prefix="{escape(prefix)}">']
    for alias, path in entries:
        lines.append(
            f'        <file alias="{escape(alias)}">{escape(str(path))}</file>'
        )
    lines += ["    </qresource>", "</RCC>", ""]
    return "\n".join(lines)


def _set_node_vars(node, node_vars):
    """Give @p node the variables its build rule reads.

    ``_build_info`` is private to pcons and there is no public way in. Without
    it the registration would be generated for no URI at all, so a pcons that
    changed it is an error here rather than a broken module later.
    """
    info = getattr(node, "_build_info", None)
    if info is None:
        raise RuntimeError(
            "qml_module() cannot pass the QML module's URI and version to"
            f" qmltyperegistrar: pcons {pcons.__version__} keeps no _build_info on the"
            " node. reflex_build/qt.py was last used with pcons 0.31"
        )
    info["vars"] = node_vars


def _metatypes_dir(qt: QtPackage) -> Path | None:
    """The directory of the metatypes files Qt installs for its own modules.

    Asked of Qt itself: ``QtPackage.metatypes_files`` tries fixed places under
    the prefix, and ``/usr/lib/metatypes`` holds the files of Qt 5 where both
    are installed.
    """
    for name in ("qtpaths6", "qmake6", "qtpaths", "qmake"):
        tool = qt.tool_path(name)
        if tool is None:
            continue
        for variable in ("QT_INSTALL_ARCHDATA", "QT_INSTALL_LIBS"):
            try:
                query = subprocess.run(
                    [tool, "-query", variable],
                    capture_output=True,
                    text=True,
                    check=True,
                )
            except (OSError, subprocess.CalledProcessError):
                break
            directory = Path(query.stdout.strip()) / "metatypes"
            if (directory / "qt6core_metatypes.json").is_file():
                return directory
    return None


def _linked_qt_modules(targets) -> set[str]:
    """The Qt modules in the public link closure of ``targets``, as ``Widgets``."""
    seen = {}
    pending = list(targets)
    while pending:
        target = pending.pop()
        if isinstance(target, str) or target.name in seen:
            continue
        seen[target.name] = target
        pending.extend(target.public.link_libs)
    return {name.removeprefix("Qt6") for name in seen if name.startswith("Qt6")}


def _foreign_metatypes(
    name: str, qt: QtPackage | None, modules: set[str]
) -> list[Path]:
    """The metatypes files of ``modules``, for the QML module ``name``."""
    directory = None if qt is None else _metatypes_dir(qt)
    if directory is None:
        print(
            f"-- {name}: Qt's metatypes not found, qmllint will not know its base classes"
        )
        return []
    found = []
    for module in sorted(modules):
        file = directory / f"qt6{module.lower()}_metatypes.json"
        if file.is_file():
            found.append(file)
        else:
            print(
                f"-- {name}: no metatypes for Qt {module}, qmllint will not know its classes"
            )
    return found


def qml_module(name, env, *, uri, qml_files, metatypes, link=(), version="1.0"):
    """Build a QML module whose types come from a metatypes document.

    The reflex equivalent of ``project.QtQmlModule``, for a module moc never
    sees: ``metatypes`` is the document ``add_metatypes`` writes, and it goes
    to ``qmltyperegistrar`` as it is. A ``Q_OBJECT`` class in the same module
    is therefore not published - merging the two documents is what stock
    ``QtQmlModule`` would have to do, and no caller needs it.

    ``qml_files`` are project-root relative, as stock ``QtQmlModule`` takes
    them, and alone among the paths a build script writes: ``sources``,
    ``include_dirs`` and ``add_metatypes``'s ``include_roots`` are all relative
    to the script's own directory. A caller naming one directory twice should
    derive the root-relative spelling from ``project.current_dir`` rather than
    write it out. Each file is embedded under ``:/qt/qml/<uri as path>/`` next
    to a synthesized ``qmldir`` and the generated ``.qmltypes``, and its stem
    names the QML type.

    The registrar is given the metatypes of Core, Qml and every Qt module in
    ``link``, and the ``qmldir`` depends on the QML module that exports those
    types. Without both a class over ``QAbstractListModel`` or ``QQuickItem`` has
    a base ``qmllint`` cannot resolve. Link the module of each Qt class a
    published type derives.

    Returns an object target, so ``app.link(module)`` pulls the registration
    and the resources into the application.
    """
    project = context.current_project
    if not env.has_tool("qt"):
        raise RuntimeError(
            "qml_module() needs the qt toolchain on the environment. "
            "Call use_qt(project, env, [...]) first."
        )

    major, _, minor = version.partition(".")
    minor = minor or "0"
    uri_path = uri.replace(".", "/")
    root = project.root_dir
    qt_dir = Path(env.get("build_dir", "build")) / f"qt.{name}"
    qmltypes_name = f"{name}.qmltypes"

    target = project.ObjectLibrary(name, env, sources=[])
    if link:
        target.link(*link)

    registrar = env.qt.TypeRegistrar(
        qt_dir / f"{name}_qmltyperegistrations.cpp", [metatypes]
    )[0]
    qt_modules = _linked_qt_modules(link) | {"Core", "Qml"}
    foreign = _foreign_metatypes(name, qt_install(project, env), qt_modules)
    registrar.implicit_deps.extend(project.node(file) for file in foreign)
    _set_node_vars(
        registrar,
        {
            "QMLURI": uri,
            "QMLMAJOR": major,
            "QMLMINOR": minor,
            "QMLTYPES": PathToken(
                path=str(
                    (qt_dir / qmltypes_name).resolve().relative_to(build_dir.resolve())
                ),
                path_type="build",
            ),
            "QMLFOREIGN": ["--foreign-types", ",".join(map(str, foreign))]
            if foreign
            else [],
        },
    )

    qmldir = [
        f"module {uri}",
        f"typeinfo {qmltypes_name}",
        f"prefer :/qt/qml/{uri_path}/",
        f"depends {'QtQuick' if 'Quick' in qt_modules else 'QtQml'}",
    ]
    qmldir += [
        f"{Path(qml).stem} {major}.{minor} {Path(qml).name}" for qml in qml_files
    ]
    _write_if_changed(root / qt_dir / "qmldir", "\n".join(qmldir) + "\n")

    entries = [(Path(qml).name, root / qml) for qml in qml_files]
    entries.append(("qmldir", root / qt_dir / "qmldir"))
    entries.append((qmltypes_name, root / qt_dir / qmltypes_name))
    qrc = qt_dir / f"{name}.qrc"
    _write_if_changed(root / qrc, _qrc_document(f"/qt/qml/{uri_path}", entries))

    resources = env.qt.Rcc(qt_dir / f"qrc_{name}.cpp", qrc, name=f"qml_{name}")[0]
    resources.implicit_deps.append(registrar)

    target.add_sources([registrar, resources])
    return target
