"""PlatformIO post-build action for the OTA image digest."""

from hashlib import sha256
from pathlib import Path

Import("env")


def write_checksum(target, source, env):
    image = Path(str(target[0]))
    digest = sha256(image.read_bytes()).hexdigest()
    image.with_suffix(image.suffix + ".sha256").write_text(
        f"{digest}  {image.name}\n", encoding="ascii"
    )


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", write_checksum)
