"""Serve the dashboard's confirmed state and restricted device information."""

from dataclasses import asdict

import voluptuous as vol

from homeassistant.auth.permissions.const import POLICY_CONTROL, POLICY_READ
from homeassistant.components import websocket_api
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import config_validation as cv

from .api import ApiError
from .calibration_maps import CalibrationError
from .calibration_ws import _entry
from .const import DOMAIN, EFFECTS, EFFECT_DIMENSIONS


@websocket_api.websocket_command({
    vol.Required("type"): f"{DOMAIN}/studio",
    vol.Required("entity_id"): cv.entity_id,
    vol.Required("operation"): vol.In(("status", "light", "playlists", "schedule", "device")),
    vol.Optional("patch"): vol.All({
        vol.Optional("on"): bool,
        vol.Optional("brightness"): vol.All(int, vol.Range(min=1, max=255)),
        vol.Optional("effect"): vol.In(EFFECTS),
    }, vol.Length(min=1)),
})
@websocket_api.async_response
async def ws_studio(hass, connection, msg):
    operation = msg["operation"]
    user = connection.user
    permission = POLICY_CONTROL if operation == "light" else POLICY_READ
    if (
        user is None or not user.permissions.check_entity(msg["entity_id"], permission)
        or (operation == "device" and not user.is_admin)
    ):
        connection.send_error(msg["id"], "unauthorized", "Access denied")
        return

    try:
        coordinator = _entry(hass, msg["entity_id"]).runtime_data
        if operation == "device":
            result = await coordinator.async_device_details()
        elif operation in ("playlists", "schedule"):
            result = await coordinator.async_read_automation(operation)
        else:
            if operation == "light":
                await coordinator.async_apply(msg["patch"])
            state = coordinator.data
            result = {
                "connected": coordinator.last_update_success,
                "confirmed_at": coordinator.last_confirmed.isoformat(),
                "state": asdict(state),
                "automation": coordinator.automation_supported,
                "effects": [
                    effect for effect in coordinator.effect_ids
                    if EFFECT_DIMENSIONS.get(effect, 0) <= state.map_dimensions
                ],
            }
    except KeyError:
        connection.send_error(msg["id"], "invalid_format", "A required field is missing")
    except (ApiError, CalibrationError, HomeAssistantError) as exc:
        connection.send_error(msg["id"], "studio_failed", str(exc))
    else:
        connection.send_result(msg["id"], result)


def register_studio(hass):
    websocket_api.async_register_command(hass, ws_studio)
