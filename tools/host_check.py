"""Compile the actual firmware UI with headless LVGL 9; run checks and render it."""
from pathlib import Path
import json
import hashlib
import os
import subprocess
from PIL import Image, ImageOps, ImageDraw

root = Path(__file__).resolve().parents[1]
zig = Path(os.environ.get('ZIG_EXE', root / '.host/ziglang/zig.exe'))
lvgl = root / '.deps/lvgl'
if not zig.exists():
    raise SystemExit('Set ZIG_EXE to Zig 0.14.1, or install ziglang==0.14.1 in the original project .host.')
if not lvgl.exists():
    subprocess.run(['git', 'clone', '--depth', '1', '--branch', 'v9.5.0', 'https://github.com/lvgl/lvgl.git', str(lvgl)], check=True)
sha = subprocess.check_output(['git', '-C', str(lvgl), 'rev-parse', 'HEAD'], text=True).strip()
if sha != '85aa60d18b3d5e5588d7b247abf90198f07c8a63':
    raise SystemExit(f'Unexpected LVGL checkout: {sha}')
os.environ['ZIG_GLOBAL_CACHE_DIR'] = str(root / '.zig-cache/global')
os.environ['ZIG_LOCAL_CACHE_DIR'] = str(root / '.zig-cache/local')
sources = [p.relative_to(root).as_posix() for p in sorted((lvgl / 'src').rglob('*.c'))]
cpp_sources = ['src/ui/DesktopUi.cpp', 'src/ui/Arcade.cpp', 'src/ui/ArcadePlus.cpp', 'src/ui/ArcadeArt.cpp', 'src/ui/LabCommand.cpp', 'src/ui/SystemPanel.cpp', 'src/ui/RadioPanel.cpp', 'tools/host_main.cpp']
sources += cpp_sources
cpp_count = len(cpp_sources)
digest=hashlib.sha256()
for header in sorted([*root.glob('include/**/*.h'),*root.glob('tools/*.h')]):
    if header.name=='Secrets.h': continue
    digest.update(header.relative_to(root).as_posix().encode());digest.update(header.read_bytes())
build = '''const std = @import("std");
pub fn build(b: *std.Build) void {
    const exe = b.addExecutable(.{.name="desktop-host", .target=b.standardTargetOptions(.{}), .optimize=.ReleaseSafe});
    exe.addIncludePath(b.path("include"));
    exe.addIncludePath(b.path("tools"));
    exe.addIncludePath(b.path(".deps/lvgl"));
    exe.addIncludePath(b.path("managed_components/bblanchon__arduinojson/src"));
    exe.addCSourceFiles(.{.files=&.{SOURCES}, .flags=&.{"-DLV_CONF_INCLUDE_SIMPLE", "-std=c++17", "-Wall", "-Wextra", "HEADER_DIGEST"}});
    exe.linkLibC();exe.linkLibCpp();b.installArtifact(exe);
}
'''
build=build.replace('HEADER_DIGEST','-DDESKTOP_HEADERS=0x'+digest.hexdigest()[:16])
# Give C and C++ their own language flags.
c_files = ',\n'.join(json.dumps(s) for s in sources[:-cpp_count])
cpp_files = ',\n'.join(json.dumps(s) for s in sources[-cpp_count:])
build = build.replace('SOURCES', cpp_files).replace('    exe.linkLibC();',
    '    exe.addCSourceFiles(.{.files=&.{' + c_files + '}, .flags=&.{"-DLV_CONF_INCLUDE_SIMPLE", "-std=c99"}});\n    exe.linkLibC();')
(root / 'build.zig').write_text(build, encoding='utf-8')
subprocess.run([str(zig), 'build', '-j4', '--prefix', 'build-host'], cwd=root, check=True)
(root / 'evidence').mkdir(exist_ok=True)
# Replay one archived Gladiator camera frame behind the actual LVGL controls.
with Image.open(root / 'tools/fixtures/gladiator-camera.jpg') as source:
    rgb = source.convert('RGB')
    assert rgb.size == (320, 240)
    pixels = bytearray()
    for red, green, blue in rgb.getdata():
        pixels.extend((((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3)).to_bytes(2, 'little'))
    (root / 'build-host/pilot-camera.rgb565').write_bytes(pixels)
subprocess.run([str(root / 'build-host/bin/desktop-host.exe')], cwd=root, check=True)
transport_exe=root/'build-host/bin/http-transport-check.exe'
subprocess.run([str(zig),'c++','-std=c++17','-Wall','-Wextra','-DDESKTOP_HEADERS=0x'+digest.hexdigest()[:16],
    '-Iinclude','-Itools/idf_stubs','-Imanaged_components/bblanchon__arduinojson/src',
    'src/services/HttpTransport.cpp','tools/http_transport_check.cpp','-o',str(transport_exe)],cwd=root,check=True)
subprocess.run([str(transport_exe)],cwd=root,check=True)
for name in ['home', 'tools', 'timers', 'local-sensors', 'aircraft', 'aircraft-details', 'settings', 'keyboard', 'listening','voice-listening','voice-speaking','nap','system','gladiator-controller','lab-command','lab-host','lab-ai','lab-power','lab-proxmox','lab-backups','lab-backups-skipped','lab-alert','lab-stale','boot','arcade','meteor','meteor-over','merge','match','match-over','duel','drift','reactor','swarm','swarm-upgrade']:
    with Image.open(root / f'evidence/{name}.ppm') as source:
        source.save(root / f'evidence/{name}.png')
frames = []
for name in ['home-ai-warm','home-ai-loading','home-ai-asleep','arcade-paused','radio','timer-editor','ring-cameras']:
    with Image.open(root / f'evidence/{name}.ppm') as source:
        source.save(root / f'evidence/{name}.png')
for path in sorted((root / 'evidence').glob('animation-*.ppm')):
    with Image.open(path) as source:
        frames.append(source.convert('RGB').copy())
frames[0].save(root / 'evidence/character-preview.gif', save_all=True, append_images=frames[1:], duration=33, loop=0)
sheet = Image.new('RGB', (1648, 1084), '#090E17')
draw = ImageDraw.Draw(sheet)
for name, x, y in [('home', 16, 40), ('tools', 832, 40), ('settings', 16, 574), ('keyboard', 832, 574)]:
    draw.text((x, y-22), name.upper(), fill='#96A9BC')
    with Image.open(root / f'evidence/{name}.png') as source:
        sheet.paste(source, (x,y))
sheet.save(root / 'evidence/review.png')
print('Saved actual-LVGL screenshots, review.png and character-preview.gif')

wave=[]
for path in sorted((root / 'evidence').glob('idle-wave-*.ppm')):
    with Image.open(path) as source: wave.append(source.convert('RGB').copy())
wave[0].save(root / 'evidence/idle-wave.gif',save_all=True,append_images=wave[1:],duration=33,loop=0)
