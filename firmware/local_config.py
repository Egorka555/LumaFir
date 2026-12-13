"""Select the private profile on toolchains without __has_include."""

from pathlib import Path

Import("env")

profile = Path(env.subst("$PROJECT_DIR")) / "include" / "local_config.h"
if profile.is_file():
    env.Append(CPPDEFINES=["GT_LOCAL_CONFIG_AVAILABLE"])
