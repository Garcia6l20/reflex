from pcons import Project, context

from reflex_build.testing import add_test

core = context.get_target("reflex.core")

compile_only = {
    "derive",
    "meta-member-named",
    "meta-annotation-templates",
    "no-exceptions",
}

current_dir = Project.current().current_dir
for src in current_dir.glob("test-*.cpp"):
    test_name = src.stem.removeprefix("test-")
    test = add_test(
        test_name,
        [src.name],
        [core],
        group="core",
        discover=None if test_name in compile_only else "doctest",
    )
    if test_name == "no-exceptions":
        test.private.compile_flags.append("-fno-exceptions")
    print(f"-- Test added: {test.name}")

