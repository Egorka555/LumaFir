"""Entity-authorized tools for installed effects and portable library data."""

from asyncio import Lock

import voluptuous as vol

from homeassistant.auth.permissions.const import POLICY_CONTROL, POLICY_READ
from homeassistant.components import websocket_api
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import config_validation as cv
from homeassistant.helpers.storage import Store

from .api import ApiError
from .calibration_maps import CalibrationError
from .calibration_ws import _entry
from .const import DOMAIN

_LIBRARY = "gyvertwink-effects-library-v1"
_PRESETS = ("preset_list", "preset_save", "preset_rename", "preset_delete")


@websocket_api.websocket_command({
    vol.Required("type"): f"{DOMAIN}/effects",
    vol.Required("entity_id"): cv.entity_id,
    vol.Required("operation"): vol.In(("get", "backup", "save", "restore", "preview", "cancel", "keep", *_PRESETS)),
    vol.Optional("data"): dict,
})
@websocket_api.async_response
async def ws_effects(hass, connection, msg):
    operation = msg["operation"]
    permission = POLICY_READ if operation in ("get", "backup", "preset_list") else POLICY_CONTROL
    user = connection.user
    if (
        user is None or not user.permissions.check_entity(msg["entity_id"], permission)
        or (operation == "restore" and not user.is_admin)
    ):
        connection.send_error(msg["id"], "unauthorized", "Access to this light is required")
        return

    try:
        entry = _entry(hass, msg["entity_id"])
        coordinator = entry.runtime_data
        storage = Store(hass, 1, f"{DOMAIN}.effect-library.{entry.entry_id}", atomic_writes=True)
        if operation == "get":
            result = await coordinator.async_effects_catalog()
        elif operation in ("preview", "keep", "cancel"):
            method = {"preview": "POST", "keep": "PUT", "cancel": "DELETE"}[operation]
            state = await coordinator.async_preview_command(method, msg["data"] if method == "POST" else None)
            result = {"effect": state.effect, "palette": state.palette, "speed": state.speed,
                      "scale": state.scale, "reverse": state.reverse, "preview": state.preview,
                      "options": state.options}
        elif operation == "preset_list":
            result = await coordinator.async_effect_presets(msg["data"]["effect"])
        else:
            lock = hass.data.setdefault(f"{DOMAIN}.effect-library-locks", {}).setdefault(entry.entry_id, Lock())
            async with lock:
                if operation == "backup":
                    try:
                        result = {"format": _LIBRARY, "library": await coordinator.async_effects_backup()}
                    except ApiError:
                        result = await storage.async_load()
                        if not result:
                            raise
                elif operation in ("save", "restore"):
                    data = msg["data"]
                    library = {key: value for key, value in data.items() if key != "effect_presets"}
                    banks = data.get("effect_presets")
                    if set(library) != {"palettes", "presets", "favorites"} or (
                        "effect_presets" in data and (operation != "restore" or not isinstance(banks, dict))
                    ):
                        raise CalibrationError("Invalid effects library")
                    if banks is not None:
                        await coordinator.async_validate_preset_backup(banks, library)
                    result = await coordinator.async_save_effects(library, replace=user.is_admin)
                    if banks is not None:
                        await coordinator.async_restore_presets(banks)
                    backup = await coordinator.async_effects_backup(result)
                    await storage.async_save({"format": _LIBRARY, "library": backup})
                else:
                    data = msg["data"]
                    effect = data["effect"]
                    command = {key: value for key, value in data.items() if key != "effect"}
                    command["operation"] = operation.removeprefix("preset_")
                    result = await coordinator.async_effect_presets(effect, command)
                    backup = await coordinator.async_effects_backup()
                    await storage.async_save({"format": _LIBRARY, "library": backup})
    except KeyError:
        connection.send_error(msg["id"], "invalid_format", "A required field is missing")
    except PermissionError as exc:
        connection.send_error(msg["id"], "unauthorized", str(exc))
    except (ApiError, CalibrationError, HomeAssistantError, ValueError) as exc:
        connection.send_error(msg["id"], "effects_failed", str(exc))
    else:
        connection.send_result(msg["id"], result)


def register_effects(hass):
    websocket_api.async_register_command(hass, ws_effects)
