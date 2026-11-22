"""Administrator-only calibration transport and independent map storage."""

from asyncio import Lock

import voluptuous as vol

from homeassistant.components import websocket_api
from homeassistant.config_entries import ConfigEntryState
from homeassistant.core import HomeAssistant
from homeassistant.helpers import config_validation as cv, entity_registry as er
from homeassistant.helpers.storage import Store

from .api import ApiError
from .calibration_maps import (
    CalibrationError, VIEWS, capture_timestamp, map_2d, validate_capture,
    validate_original, validate_saved_3d,
)
from .const import DOMAIN
from .spatial_map import pack_spatial_map

_BUNDLE = "gyvertwink-calibration-bundle-v1"
_STORAGE = f"{DOMAIN}_calibration_maps"


def _calculate(captures: dict, pitch: float) -> dict:
    from .calibration_geometry import reconstruct

    return reconstruct(captures, pitch)


class Maps:
    def __init__(self, hass: HomeAssistant, entry_id: str):
        self.hass = hass
        self.store = Store(hass, 1, f"{DOMAIN}.calibration.{entry_id}", atomic_writes=True)
        self.lock = Lock()

    async def get(self) -> dict:
        payload = await self.store.async_load()
        return payload or {"format": _BUNDLE, "captures": {}}

    async def capture(self, capture: dict) -> dict:
        async with self.lock:
            data = await self.get()
            view = capture["view"]
            if view == "2d":
                data = {**data, "capture_2d": capture, "map_2d": map_2d(capture)}
            else:
                data = {**data, "captures": {**data["captures"], view: capture}}
            await self.store.async_save(data)
            return data

    async def reconstruct(self, pitch: float) -> dict:
        async with self.lock:
            snapshots = (await self.get())["captures"]
        model = await self.hass.async_add_executor_job(_calculate, snapshots, pitch)
        async with self.lock:
            latest = await self.get()
            if latest["captures"] != snapshots:
                raise CalibrationError("Views changed during reconstruction; run it again")
            data = {**latest, "map_3d": model, "map_3d_views": {
                view: capture["created"] for view, capture in snapshots.items()
            }}
            await self.store.async_save(data)
            return data

    async def import_bundle(self, bundle: dict, expected: int) -> dict:
        original = None
        updates: dict = {}
        if bundle.get("format") == _BUNDLE:
            if bundle.get("original") is not None:
                original = validate_original(bundle["original"])
            if bundle.get("capture_2d") is not None:
                capture = validate_capture(bundle["capture_2d"], "2d", preserve_timestamp=True)
                _same_count(capture, expected)
                updates.update(capture_2d=capture, map_2d=map_2d(capture))
            views = bundle.get("captures", {})
            if not isinstance(views, dict) or set(views) - set(VIEWS):
                raise CalibrationError("Invalid imported views")
            captures = {}
            for view, raw in views.items():
                capture = validate_capture(raw, view, preserve_timestamp=True)
                _same_count(capture, expected)
                captures[view] = capture
            if captures:
                updates["captures"] = captures
            if bundle.get("map_3d") is not None:
                model = validate_saved_3d(bundle["map_3d"])
                _same_count(model, expected)
                references = bundle.get("map_3d_views")
                if not isinstance(references, dict) or set(references) != set(VIEWS):
                    raise CalibrationError("Invalid references for imported 3D model")
                updates["map_3d"] = model
                updates["map_3d_views"] = {view: capture_timestamp(stamp) for view, stamp in references.items()}
        else:
            original = validate_original(bundle)

        if original is not None:
            _same_count(original, expected)
        async with self.lock:
            data = await self.get()
            if original is not None:
                previous = data.get("original")
                if previous is not None and previous != original:
                    raise CalibrationError("An existing original map is immutable")
                updates["original"] = original
            data = {**data, **updates}
            await self.store.async_save(data)
            return data


def _same_count(data: dict, expected: int) -> None:
    if data["led_count"] != expected:
        raise CalibrationError(f"Map must contain {expected} LED slots for this device")


def _entry(hass: HomeAssistant, entity_id: str):
    registry_entry = er.async_get(hass).async_get(entity_id)
    if (
        not entity_id.startswith("light.") or registry_entry is None
        or registry_entry.platform != DOMAIN or not registry_entry.config_entry_id
    ):
        raise CalibrationError("Select a LumaFir light")
    entry = hass.config_entries.async_get_entry(registry_entry.config_entry_id)
    if entry is None or entry.state is not ConfigEntryState.LOADED:
        raise CalibrationError("LumaFir integration is unavailable")
    return entry


@websocket_api.websocket_command({
    vol.Required("type"): f"{DOMAIN}/calibration",
    vol.Required("entity_id"): cv.entity_id,
    vol.Required("operation"): vol.In(("get", "import", "capture", "reconstruct", "apply_map", "begin", "led", "finish")),
    vol.Optional("session"): vol.All(int, vol.Range(min=1, max=0xffffffff)),
    vol.Optional("index"): vol.All(int, vol.Range(min=-1, max=499)),
    vol.Optional("view"): vol.In((*VIEWS, "2d")),
    vol.Optional("map_kind"): vol.In(("original", "2d", "3d")),
    vol.Optional("data"): dict,
    vol.Optional("pitch_cm"): vol.All(vol.Coerce(float), vol.Range(min=0.5, max=100)),
})
@websocket_api.async_response
async def ws_calibration(hass, connection, msg):
    if connection.user is None or not connection.user.is_admin:
        connection.send_error(msg["id"], "unauthorized", "Calibration requires an administrator")
        return
    try:
        entry = _entry(hass, msg["entity_id"])
        coordinator = entry.runtime_data
        stores = hass.data[_STORAGE]
        if entry.entry_id not in stores:
            stores[entry.entry_id] = Maps(hass, entry.entry_id)
        maps = stores[entry.entry_id]
        operation = msg["operation"]
        if operation == "get":
            result = await maps.get()
        elif operation == "import":
            result = await maps.import_bundle(msg["data"], await coordinator.async_led_count())
        elif operation == "capture":
            capture = validate_capture(msg["data"], msg["view"])
            _same_count(capture, await coordinator.async_led_count())
            result = await maps.capture(capture)
        elif operation == "reconstruct":
            result = await maps.reconstruct(msg.get("pitch_cm", 5))
        elif operation == "apply_map":
            payload = pack_spatial_map(await maps.get(), msg["map_kind"], await coordinator.async_led_count())
            result = await coordinator.async_apply_map(payload)
        elif operation == "begin":
            result = await coordinator.async_calibration("POST", None)
        elif operation == "led":
            result = await coordinator.async_calibration(
                "PUT", {"session": msg["session"], "index": msg["index"]}
            )
        else:
            result = await coordinator.async_calibration("DELETE", {"session": msg["session"]})
    except KeyError:
        connection.send_error(msg["id"], "invalid_format", "A required field is missing")
    except (CalibrationError, ApiError) as exc:
        connection.send_error(msg["id"], "calibration_failed", str(exc))
    else:
        connection.send_result(msg["id"], result)


def register_calibration(hass: HomeAssistant) -> None:
    hass.data.setdefault(_STORAGE, {})
    websocket_api.async_register_command(hass, ws_calibration)
