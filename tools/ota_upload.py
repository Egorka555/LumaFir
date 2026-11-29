"""Install a verified GyverTwink ESP8266 image on the local network."""

import argparse
from datetime import datetime
from getpass import getpass
from hashlib import sha256
from ipaddress import IPv4Address
import json
import os
from pathlib import Path
import re
import time
from urllib.error import HTTPError, URLError
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener

PROFILE = "gyvertwink-d1mini-4m-395-rgb-gpio5"
MAX_IMAGE = 0x100000


class OtaError(RuntimeError):
    pass


class ConnectionLost(OtaError):
    pass


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


class Controller:
    def __init__(self, host, device, api_token, technical_token):
        ip = IPv4Address(host)
        if not ip.is_private or ip.is_unspecified or ip.is_multicast or ip.is_reserved:
            raise OtaError("Use the controller's local IPv4 address")
        if not re.fullmatch(r"esp8266-[0-9a-f]{1,6}", device):
            raise OtaError("Invalid controller ID")
        self.url = f"http://{ip}/api/v1/"
        self.device = device
        self.tokens = {False: api_token, True: technical_token}
        self.opener = build_opener(ProxyHandler({}), NoRedirect())

    def request(self, route, method="GET", body=None, *, technical=False):
        headers = {"Authorization": "Bearer " + self.tokens[technical], "X-GT-Device": self.device}
        if isinstance(body, dict):
            body = json.dumps(body, separators=(",", ":")).encode()
            headers["Content-Type"] = "application/json"
        elif body is not None:
            headers["Content-Type"] = "text/plain"
        req = Request(self.url + route, method=method, headers=headers, data=body)
        try:
            with self.opener.open(req, timeout=5) as response:
                result = json.load(response)
        except HTTPError as err:
            detail = ""
            try:
                with err:
                    payload = json.loads(err.read(512))
                code = payload.get("error") if isinstance(payload, dict) else None
                if isinstance(code, str) and re.fullmatch(r"[a-z]+(?:_[a-z]+)+|unauthorized", code):
                    detail = f" ({code})"
            except (OSError, ValueError):
                pass
            raise OtaError(f"{method} {route}: HTTP {err.code}{detail}") from None
        except (OSError, URLError) as err:
            raise ConnectionLost(f"{method} {route}: connection lost") from err
        if not isinstance(result, dict):
            raise OtaError(f"{method} {route}: expected a JSON object")
        return result

    def ota(self, method="GET", body=None, *, query="", commit=False):
        status = self.request("ota/commit" if commit else "ota" + query, method, body, technical=True)
        if status.get("device_id") != self.device or status.get("profile") != PROFILE:
            raise OtaError("Unexpected controller or OTA profile")
        return status


def load_image(path, version):
    data = path.read_bytes()
    if not 0x1004 < len(data) <= MAX_IMAGE or len(data) % 4:
        raise OtaError("Unexpected firmware image size")
    for offset in (0, 0x1000):
        if data[offset] != 0xe9 or not 1 <= data[offset+1] <= 16 or data[offset+2:offset+4] != b"\x02\x40":
            raise OtaError("Expected an ESP8266 DIO/4 MiB/40 MHz image")
    if PROFILE.encode() + b"\0" not in data or version.encode() + b"\0" not in data:
        raise OtaError("The image is missing the expected OTA profile or version")
    digest = sha256(data).hexdigest()
    expected = path.with_suffix(path.suffix + ".sha256").read_text(encoding="utf-8").split()
    if not expected or digest != expected[0].lower():
        raise OtaError("Image does not match its SHA-256 file")
    return data, digest


def backup(controller, target):
    state = controller.request("state")
    if state.get("device_id") != controller.device:
        raise OtaError("Connected to a different controller")
    if state.get("preview") or state.get("calibrating"):
        raise OtaError("Finish preview or calibration before updating")
    effects = controller.request("effects")["effects"]
    snapshot = {
        "format": "gyvertwink-ota-backup-v1",
        "state": state,
        "map": controller.request("spatial-map", technical=True),
        "playlists": controller.request("playlists"),
        "schedule": controller.request("schedule"),
        "library": controller.request("effects-library"),
        "presets": {effect: controller.request("effect-presets?effect=" + effect)["slots"] for effect in effects},
    }
    geometry = snapshot["map"]
    dimensions = geometry.get("dimensions")
    if dimensions not in (0, 2, 3) or len(bytes.fromhex(geometry["points"])) != 395 * dimensions:
        raise OtaError("Incomplete spatial map backup")
    target.parent.mkdir(parents=True, exist_ok=True)
    with target.open("x", encoding="utf-8") as output:
        json.dump(snapshot, output, indent=2)
    print(f"Saved configuration backup to {target}", flush=True)


def upload(controller, image, digest, version, backup_path):
    if any(token.encode() + b"\0" not in image for token in controller.tokens.values()):
        raise OtaError("Firmware does not contain this controller's API and technical tokens")
    caps = controller.request("capabilities")
    if caps.get("ota") is not True:
        raise OtaError("Installed firmware does not support OTA")
    status = controller.ota()
    if status["active"] or len(image) > status["max_bytes"] or status["chunk_bytes"] not in (256, 1024):
        raise OtaError("Controller is busy or has an incompatible OTA protocol")
    if caps.get("firmware_version") == version:
        raise OtaError(f"This version is already installed ({version})")
    backup(controller, backup_path)
    controller.ota("POST", {"profile": PROFILE, "size": len(image), "sha256": digest})
    commit_attempted = False
    try:
        for offset in range(0, len(image), status["chunk_bytes"]):
            block = image[offset:offset + status["chunk_bytes"]]
            expected = offset + len(block)
            for attempt in range(3):
                try:
                    accepted = controller.ota("PUT", block.hex().encode(), query=f"?offset={offset}")
                except ConnectionLost:
                    accepted = controller.ota()
                    if accepted.get("active") and accepted.get("offset") == offset and attempt < 2:
                        continue
                if accepted.get("offset") != expected or accepted.get("size") != len(image):
                    raise OtaError("Controller did not confirm the chunk")
                break
            if expected == len(image) or expected // 65536 != offset // 65536:
                print(f"Verified upload progress: {expected}/{len(image)} bytes", flush=True)
        commit_attempted = True
        try:
            status = controller.ota("POST", b"", commit=True)
            if status.get("restarting") is not True:
                raise OtaError("Controller did not accept commit")
        except ConnectionLost:
            # A complete image may already be rebooting. Do not replay commit.
            pass
    finally:
        if not commit_attempted:
            try:
                controller.ota("DELETE")
            except OtaError:
                pass  # The controller also times out incomplete sessions.

    deadline = time.monotonic() + 45
    while time.monotonic() < deadline:
        time.sleep(1)
        try:
            reported = controller.request("capabilities")
            state = controller.request("state")
            if (state.get("device_id") == controller.device and
                reported.get("firmware_version") == version and reported.get("ota") is True):
                print(f"Controller confirmed firmware {version} over Wi-Fi", flush=True)
                return
        except OtaError:
            pass
    raise OtaError("No confirmation of the new version after reboot")


def read_tokens(path):
    if path is None:
        api = os.environ.get("GT_API_TOKEN") or getpass("API token: ")
        technical = os.environ.get("GT_CALIBRATION_TOKEN") or getpass("Technical token: ")
    else:
        text = path.read_text(encoding="utf-8-sig")
        values = re.findall(r'(?m)^\s*#define\s+(GT_API_TOKEN|GT_CALIBRATION_TOKEN)\s+"([^"\r\n]+)"', text)
        keys = dict(values)
        api, technical = keys.get("GT_API_TOKEN", ""), keys.get("GT_CALIBRATION_TOKEN", "")
    if min(len(api), len(technical)) < 32 or api == technical:
        raise OtaError("The controller needs valid, distinct API and technical tokens")
    return api, technical


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path)
    parser.add_argument("--host", required=True)
    parser.add_argument("--device", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--token-config", type=Path, help="Optional private local_config.h")
    parser.add_argument("--backup", type=Path)
    args = parser.parse_args()
    try:
        if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", args.version):
            raise OtaError("Expected firmware version in X.Y.Z format")
        image, digest = load_image(args.image, args.version)
        backup_path = args.backup or Path("backups") / (
            f"ota-{args.device}-{datetime.now():%Y%m%d-%H%M%S}.json"
        )
        controller = Controller(args.host, args.device, *read_tokens(args.token_config))
        upload(controller, image, digest, args.version, backup_path)
    except (OtaError, OSError, ValueError, KeyError) as err:
        parser.exit(1, f"OTA: {err}\n")


if __name__ == "__main__":
    main()
