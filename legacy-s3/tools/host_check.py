"""Build the actual LVGL pages and core checks on Windows, without a board.

Requires Python 3.10+, ziglang 0.14.1 in .host (or ZIG_EXE), and the firmware
dependencies resolved by tools/build.ps1. Outputs PPM captures into evidence/.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import subprocess
from local_ai_simulator import export_fixtures

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--event', action='store_true', help='Render and check the locked public event image')
args = parser.parse_args()

root = Path(__file__).resolve().parents[1]
# Keep compiler caches in this project rather than a migrated profile directory.
os.environ.setdefault('ZIG_GLOBAL_CACHE_DIR', str(root / '.zig-cache/global'))
os.environ.setdefault('ZIG_LOCAL_CACHE_DIR', str(root / '.zig-cache/local'))
export_fixtures(root / 'evidence/local-ai-fixtures')
(root / 'evidence/storage-fixture').mkdir(exist_ok=True)
(root / 'evidence/state-fixture').mkdir(exist_ok=True)
zig = Path(os.environ.get('ZIG_EXE', root / '.host/ziglang/zig.exe'))
lvgl = root / '.pio/libdeps/petey/lvgl'
if not zig.exists() or not lvgl.exists():
    raise SystemExit('Install ziglang==0.14.1 into .host, and resolve PlatformIO libraries first.')
files = [p.relative_to(root).as_posix() for p in (lvgl / 'src').rglob('*.c')]
files.append('src/core/CamJpgd.c')  # camera-only TJpgDec copy
# Zig's cache missed edits to headers such as tools/badge_review.h and ran a
# stale harness. A digest of every project header in the flags makes any
# header change recompile our own sources; LVGL's stay cached.
digest = hashlib.sha256()
for header in sorted([*root.glob('include/**/*.h'), *root.glob('src/**/*.h'), *root.glob('tools/*.h')]):
    digest.update(header.relative_to(root).as_posix().encode()); digest.update(header.read_bytes())
headers = f'-DPETEY_HEADERS=0x{digest.hexdigest()[:16]}'
event_flag = '-DPETEY_EVENT_BUILD=1' if args.event else '-DPETEY_EVENT_BUILD=0'
cpp = ['tools/host_main.cpp', 'src/ui/Ui.cpp', 'src/ui/DeskPages.cpp',
       'src/ui/BadgePages.cpp', 'src/ui/BadgeEffects.cpp', 'src/ui/PatchPage.cpp', 'src/ui/TreatPages.cpp', 'src/ui/Sprites.cpp', 'src/ui/ToolPages.cpp', 'src/ui/ExperiencePages.cpp', 'src/ui/PlayPage.cpp', 'src/ui/DeskFace.cpp', 'src/ui/TaskPages.cpp']
def strings(items):
    return ',\n'.join(json.dumps(x) for x in items)
build = '''const std = @import("std");
pub fn build(b: *std.Build) void {
    const exe = b.addExecutable(.{
        .name = "petey-host",
        .target = b.standardTargetOptions(.{}),
        .optimize = .ReleaseSafe,
    });
    exe.addIncludePath(b.path("include"));
    exe.addIncludePath(b.path(".pio/libdeps/petey/lvgl"));
    exe.addIncludePath(b.path(".pio/libdeps/petey/ArduinoJson/src"));
    exe.addCSourceFiles(.{.files = &.{ C_FILES }, .flags = &.{"-DLV_CONF_INCLUDE_SIMPLE", "-std=c99"}});
    exe.addCSourceFiles(.{.files = &.{ CPP_FILES }, .flags = &.{"-DLV_CONF_INCLUDE_SIMPLE", "-std=c++17", "-Wall", "-Wextra", HEADERS, EVENT_FLAG}});
    exe.linkLibC();
    exe.linkLibCpp();
    b.installArtifact(exe);
}
'''.replace('C_FILES', strings(files)).replace('CPP_FILES', strings(cpp)).replace('HEADERS', json.dumps(headers)).replace('EVENT_FLAG', json.dumps(event_flag))
(root / 'build.zig').write_text(build, encoding='utf-8')
subprocess.run([str(zig), 'build', '-j4', '--prefix', 'build-host'], cwd=root, check=True)
(root / 'evidence').mkdir(exist_ok=True)
subprocess.run([str(root / 'build-host/bin/petey-host.exe')], cwd=root, check=True)
subprocess.run([str(zig), 'c++', '-std=c++17', '-DPETEY_EVENT_BUILD=1', '-Iinclude',
                'tools/event_build_check.cpp', '-o', 'build-host/bin/petey-event-check.exe'], cwd=root, check=True)
subprocess.run([str(root / 'build-host/bin/petey-event-check.exe')], cwd=root, check=True)
