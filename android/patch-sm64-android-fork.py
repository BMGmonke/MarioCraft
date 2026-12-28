#!/usr/bin/env python3
"""Apply MarioCraft's SM64 patch to the Android-capable sm64coopdx fork."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def replace_once(source: str, old: str, new: str, label: str) -> str:
    count = source.count(old)
    if count != 1:
        raise SystemExit(f"{label}: expected exactly one insertion point, found {count}")
    return source.replace(old, new, 1)


if len(sys.argv) != 3:
    raise SystemExit("usage: patch-sm64-android-fork.py SM64_ROOT MARIOCRAFT_PATCH")

root = Path(sys.argv[1]).resolve()
patch_path = Path(sys.argv[2]).resolve()
patch = patch_path.read_text(encoding="utf-8")

# These two files diverged in the Android fork. Apply every other upstream hunk with
# Git's three-way merge, then make the equivalent two small edits against Android's layout.
blocks = re.split(r"(?=^diff --git )", patch, flags=re.MULTILINE)
skip = {
    "diff --git a/src/pc/network/version.h b/src/pc/network/version.h",
    "diff --git a/src/pc/pc_main.c b/src/pc/pc_main.c",
}
filtered = "".join(
    block for block in blocks
    if not any(block.startswith(header) for header in skip)
)
if not filtered.strip():
    raise SystemExit("filtered MarioCraft patch is empty")

tmp_path = None
try:
    with tempfile.NamedTemporaryFile(
        mode="w", encoding="utf-8", newline="\n",
        dir=root, prefix=".mariocraft-android-", suffix=".patch", delete=False
    ) as tmp:
        tmp.write(filtered)
        tmp_path = Path(tmp.name)
    subprocess.run(
        ["git", "-C", str(root), "apply", "--3way", "--whitespace=nowarn", str(tmp_path)],
        check=True,
    )
finally:
    if tmp_path is not None:
        tmp_path.unlink(missing_ok=True)

version_path = root / "src/pc/network/version.h"
version = version_path.read_text(encoding="utf-8")
version = replace_once(
    version,
    '#define WINDOW_NAME "Super Mario 64 Coop Deluxe"\n',
    '#define WINDOW_NAME "MarioCraft (Super Mario 64 Coop Deluxe)"\n',
    "version.h window title",
)
version_path.write_text(version, encoding="utf-8")

main_path = root / "src/pc/pc_main.c"
main = main_path.read_text(encoding="utf-8")
main = replace_once(
    main,
    '#include "pc/mumble/mumble.h"\n',
    '#include "pc/mumble/mumble.h"\n#include "pc/mariocraft/mariocraft.h"\n',
    "pc_main.c include",
)
main = replace_once(
    main,
    """    if (configWindow.vsync && displayRefreshRate <= refreshRate) {
        shouldDelay = false;
        refreshRate = displayRefreshRate;
    }
""",
    """    if (configWindow.vsync && displayRefreshRate <= refreshRate) {
        shouldDelay = false;
        refreshRate = displayRefreshRate;
    }
    // MarioCraft: Minecraft draws a frame for every frame drawn here, so never run unlimited.
    extern void mariocraft_limit_frames(u32 *refreshRate, bool *shouldDelay, u32 displayRefreshRate);
    mariocraft_limit_frames(&refreshRate, &shouldDelay, displayRefreshRate);
""",
    "frame pacing hook",
)
main = replace_once(
    main,
    "        set_sequence_player_volume(SEQ_PLAYER_LEVEL, (f32)configMusicVolume / 127.0f * (f32)gLuaVolumeLevel / 127.0f);\n",
    """        // MarioCraft: Minecraft's music replaces SM64's level music.
        extern bool mariocraft_music_replaced(void);
        f32 musicScale = mariocraft_music_replaced() ? 0.0f : 1.0f;
        set_sequence_player_volume(SEQ_PLAYER_LEVEL, (f32)configMusicVolume / 127.0f * (f32)gLuaVolumeLevel / 127.0f * musicScale);
""",
    "music replacement hook",
)
main = replace_once(
    main,
    "    network_player_init();\n",
    "    network_player_init();\n    mariocraft_init();\n",
    "companion initialization hook",
)
main = replace_once(
    main,
    "#ifndef TARGET_ANDROID\n        mumble_update();\n#endif\n#ifdef DEBUG\n",
    "#ifndef TARGET_ANDROID\n        mumble_update();\n#endif\n        mariocraft_update();\n#ifdef DEBUG\n",
    "companion update hook",
)
main_path.write_text(main, encoding="utf-8")
print("Applied MarioCraft changes to Android SM64 fork:", root)
