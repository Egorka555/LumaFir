"""Client for the firmware's local v1 state API."""

from dataclasses import dataclass, field
from ipaddress import IPv4Address
import re

from aiohttp import ClientError, ClientSession, ClientTimeout

from .const import BASE_EFFECTS, EFFECTS


class ApiError(Exception):
    """The device could not provide a confirmed response."""


class InvalidToken(ApiError):
    """The device rejected API authentication."""


class DeviceBusy(ApiError):
    """The device rejected a command during another operation."""


class PairingClosed(ApiError):
    """The device is not accepting pairing now."""


async def pair(session: ClientSession, url: str) -> tuple[str, str]:
    """Ask the controller for its tokens while its pairing window is open.

    Firmware 0.7.0+ opens the window after first setup, after the button is
    held for 5 s, or when a paired phone opens it. Returns (api, technical).
    """
    try:
        async with session.post(
            f"{url}/pair", timeout=ClientTimeout(total=5), allow_redirects=False
        ) as response:
            if response.status == 403:
                raise PairingClosed("The controller is not accepting pairing now")
            if response.status != 200:
                raise ApiError(f"Device returned HTTP {response.status}")
            payload = await response.json()
    except (ClientError, TimeoutError, ValueError) as err:
        raise ApiError("Device response unavailable or invalid") from err
    if not isinstance(payload, dict) or not isinstance(payload.get("api_token"), str):
        raise ApiError("Expected the controller tokens")
    technical = payload.get("technical_token")
    return payload["api_token"], technical if isinstance(technical, str) else ""


@dataclass(frozen=True)
class State:
    device_id: str
    on: bool
    brightness: int
    effect: str
    playlist: int = 0
    position: int = 0
    paused: bool = False
    preview: bool = False
    speed: int = 50
    scale: int = 100
    reverse: bool = False
    save_pending: bool = False
    calibrating: bool = False
    palette: int = 0
    map_dimensions: int = 0
    options: dict = field(default_factory=dict)


def device_url(host: str, port: int) -> str:
    """Use an explicit local IPv4 endpoint and fixed API path."""
    ip = IPv4Address(host.strip())
    if not (ip.is_private or ip.is_link_local) or (
        ip.is_unspecified or ip.is_multicast or ip.is_reserved
    ):
        raise ValueError("Expected a local IPv4 address")
    return f"http://{ip}:{port}/api/v1"


class Client:
    def __init__(self, session: ClientSession, url: str, token: str) -> None:
        self._session = session
        self._url = url
        self._headers = {"Authorization": f"Bearer {token}"}
        self.effect_ids = BASE_EFFECTS
        self.effect_presets_supported = False

    async def _request(
        self, method: str, path: str, *, device_id: str | None = None,
        technical_token: str | None = None, **kwargs
    ) -> dict:
        headers = self._headers
        if technical_token is not None:
            headers = {"Authorization": f"Bearer {technical_token}"}
        if device_id is not None:
            headers = {**headers, "X-GT-Device": device_id}
        try:
            async with self._session.request(
                method,
                f"{self._url}/{path}",
                headers=headers,
                timeout=ClientTimeout(total=4),
                allow_redirects=False,
                **kwargs,
            ) as response:
                if response.status == 401:
                    raise InvalidToken("Device rejected API authentication")
                if response.status == 409:
                    body = await response.json()
                    if isinstance(body, dict) and body.get("error") == "effect_requires_map":
                        raise DeviceBusy("Load a compatible 2D or 3D map first")
                    if isinstance(body, dict) and body.get("error") == "preset_changed":
                        raise DeviceBusy("The preset changed. Reload the slots and try again.")
                    if isinstance(body, dict) and body.get("error") == "preset_storage_unavailable":
                        raise DeviceBusy("Preset Flash storage is unavailable")
                    raise DeviceBusy("Controller is busy or the calibration session expired")
                if response.status != 200:
                    raise ApiError(f"Device returned HTTP {response.status}")
                payload = await response.json()
        except (ClientError, TimeoutError, ValueError) as err:
            raise ApiError("Device response unavailable or invalid") from err
        if not isinstance(payload, dict):
            raise ApiError("Expected a JSON object")
        return payload

    async def check_version(self) -> bool:
        data = await self.capabilities()
        if type(data.get("api_version")) is not int or data["api_version"] != 1:
            raise ApiError("Unsupported device API version")
        self.effect_presets_supported = data.get("effect_presets") is True
        self.preset_transactions = data.get("preset_transactions") is True
        await self.effects_catalog()
        return data.get("playlists") is True and data.get("preview") is True

    async def effects_catalog(self) -> list[dict]:
        data = await self._request("GET", "effects")
        ids = data.get("effects")
        if not isinstance(ids, list) or not all(effect in ids for effect in BASE_EFFECTS):
            raise ApiError("Incompatible effect catalog")
        self.effect_ids = tuple(dict.fromkeys(
            effect for effect in ids if isinstance(effect, str) and effect in EFFECTS
        ))
        catalog = data.get("catalog", [])
        if not isinstance(catalog, list) or any(not isinstance(item, dict) for item in catalog):
            raise ApiError("Invalid effect catalog")
        return [item for item in catalog if item.get("id") in self.effect_ids]

    async def effects_library(self, device_id: str, payload: dict | None = None) -> dict:
        if payload is None:
            return await self._request("GET", "effects-library")
        return await self._request("PUT", "effects-library", device_id=device_id, json=payload)

    async def _preset_request(self, device_id: str, effect: str, payload: dict | None) -> dict:
        if effect not in self.effect_ids or not self.effect_presets_supported:
            raise ApiError("Independent presets require firmware 0.5.1 or later")
        options = {} if payload is None else {"json": payload, "device_id": device_id}
        return await self._request(
            "GET" if payload is None else "PUT", "effect-presets",
            params={"effect": effect}, **options,
        )

    async def validate_preset_bank(self, device_id: str, effect: str, slots: list, palettes: int) -> None:
        if getattr(self, "preset_transactions", False):
            for slot in slots:
                result = await self._preset_request(device_id, effect, {"validate_slot": slot, "validate_palettes": palettes})
                if result.get("valid") is not True:
                    raise ApiError("Controller did not validate a preset")
            return
        result = await self._preset_request(device_id, effect, {"slots": slots, "validate_palettes": palettes})
        if result.get("valid") is not True:
            raise ApiError("Controller did not validate the preset bank")

    async def effect_presets(self, device_id: str, effect: str, payload: dict | None = None) -> list:
        if getattr(self, "preset_transactions", False) and payload is not None and set(payload) == {"slots"}:
            if not isinstance(payload["slots"], list) or len(payload["slots"]) != 10:
                raise ApiError("Invalid preset bank")
            started = await self._preset_request(device_id, effect, {"operation": "begin"})
            transaction = started.get("transaction")
            if type(transaction) is not int or not transaction:
                raise ApiError("Controller did not start the preset transaction")
            for index, preset in enumerate(payload["slots"]):
                result = await self._preset_request(device_id, effect, {
                    "operation": "stage", "transaction": transaction, "slot": index, "preset": preset,
                })
                if result.get("valid") is not True:
                    raise ApiError("Controller did not stage a preset")
            payload = {"operation": "commit", "transaction": transaction}
        data = await self._preset_request(device_id, effect, payload)
        slots = data.get("slots")
        if not isinstance(slots, list) or len(slots) != 10 or any(
            slot is not None and not isinstance(slot, dict) for slot in slots
        ):
            raise ApiError("Invalid preset bank")
        return slots

    async def capabilities(self) -> dict:
        return await self._request("GET", "capabilities")

    async def automation(
        self, method: str, endpoint: str, device_id: str, payload: dict | None
    ) -> dict:
        options = {"json": payload} if payload is not None else {}
        return await self._request(method, endpoint, device_id=device_id, **options)

    async def led_count(self) -> int:
        count = (await self._request("GET", "capabilities")).get("led_count")
        if type(count) is not int or not 1 <= count <= 500:
            raise ApiError("Controller did not report a valid LED count")
        return count

    async def calibration(
        self, method: str, device_id: str, token: str, payload: dict | None
    ) -> dict:
        options = {"json": payload} if payload is not None else {}
        return await self._request(
            method, "calibration", device_id=device_id, technical_token=token, **options
        )

    async def spatial_map(self, device_id: str, token: str, payload: dict) -> dict:
        return await self._request(
            "PUT", "spatial-map", device_id=device_id, technical_token=token, json=payload
        )

    async def state(
        self, *, device_id: str | None = None, patch: dict | None = None
    ) -> State:
        if patch is None:
            data = await self._request("GET", "state")
        else:
            data = await self._request(
                "PATCH", "state", device_id=device_id, json=patch
            )

        return self.decode_state(data, device_id=device_id, patch=patch)

    @staticmethod
    def decode_state(data: dict, *, device_id: str | None = None, patch: dict | None = None) -> State:
        reported_id = data.get("device_id")
        on = data.get("on")
        brightness = data.get("brightness")
        effect = data.get("effect")
        if (
            not isinstance(reported_id, str)
            or re.fullmatch(r"esp8266-[0-9a-f]{1,6}", reported_id) is None
            or type(on) is not bool
            or type(brightness) is not int
            or not 1 <= brightness <= 255
            or not isinstance(effect, str)
            or effect not in EFFECTS
        ):
            raise ApiError("Malformed light state")
        if device_id is not None and reported_id != device_id:
            raise ApiError("Unexpected controller at the configured address")
        if patch is not None and any(
            data.get(key) != value for key, value in patch.items()
        ):
            raise ApiError("Reported state does not match the command")
        automation = {
            key: data.get(key, default)
            for key, default in (
                ("playlist", 0), ("position", 0), ("paused", False),
                ("preview", False), ("speed", 50), ("scale", 100),
                ("reverse", False), ("save_pending", False),
                ("calibrating", False),
                ("palette", 0), ("map_dimensions", 0),
            )
        }
        for key, max_value in (("playlist", 4), ("position", 12), ("speed", 100), ("scale", 100)):
            value = automation[key]
            minimum = 1 if key == "scale" else 0
            if type(value) is not int or not minimum <= value <= max_value:
                raise ApiError("Malformed playback state")
        if any(
            type(automation[key]) is not bool
            for key in ("paused", "preview", "reverse", "save_pending", "calibrating")
        ):
            raise ApiError("Malformed playback flags")
        if type(automation["palette"]) is not int or not 0 <= automation["palette"] <= 7:
            raise ApiError("Malformed palette ID")
        if type(automation["map_dimensions"]) is not int or automation["map_dimensions"] not in (0, 2, 3):
            raise ApiError("Malformed spatial dimensions")
        options = data.get("options", {})
        if not isinstance(options, dict):
            raise ApiError("Malformed effect options")
        return State(reported_id, on, brightness, effect, **automation, options=options)
