# PlatformIO pre-build script: writes the git version to FwVersion.h, shown on
# the web page's System card. The file is only rewritten when the version
# changes, so it does not trigger needless rebuilds.
import os
import subprocess

Import("env")  # noqa: F821  (provided by PlatformIO)

try:
    version = subprocess.check_output(
        ["git", "describe", "--always", "--dirty"], cwd=env["PROJECT_DIR"], text=True).strip()  # noqa: F821
except (OSError, subprocess.CalledProcessError):
    version = "unknown"

folder = os.path.join(env.subst("$BUILD_DIR"), "generated")  # noqa: F821
path = os.path.join(folder, "FwVersion.h")
text = '#pragma once\n#define FW_VERSION "%s"\n' % version
os.makedirs(folder, exist_ok=True)
if not os.path.exists(path) or open(path).read() != text:
    with open(path, "w") as f:
        f.write(text)
env.Append(CPPPATH=[folder])  # noqa: F821
