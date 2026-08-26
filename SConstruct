#!/usr/bin/env python
"""Build the Donjon 3D GDExtension shared library.

Usage:
    scons platform=windows target=template_debug api_version=4.6
"""

env = SConscript("godot-cpp/SConstruct")

env.Append(CPPPATH=["src/"])

# Chinese UI text lives in the C++ sources as UTF-8 literals; make MSVC treat
# the sources as UTF-8 instead of guessing a codepage.
if env["platform"] == "windows":
    env.Append(CCFLAGS=["/utf-8"])

sources = Glob("src/*.cpp")

if env["platform"] == "macos":
    library = env.SharedLibrary(
        "demo/bin/donjon3d.{}.{}.framework/donjon3d".format(env["platform"], env["target"]),
        source=sources,
    )
else:
    library = env.SharedLibrary(
        "demo/bin/donjon3d{}{}".format(env["suffix"], env["SHLIBSUFFIX"]),
        source=sources,
    )

Default(library)
