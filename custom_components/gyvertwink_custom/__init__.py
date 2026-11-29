"""Set up the LumaFir integration."""

from asyncio import Lock
from datetime import datetime, timedelta
import logging

from homeassistant.config_entries import ConfigEntry
from homeassistant.components.http import StaticPathConfig
from homeassistant.const import CONF_HOST, CONF_PORT, CONF_TOKEN, Platform
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.config_validation import config_entry_only_config_schema
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.service import async_register_platform_entity_service
from homeassistant.helpers.typing import ConfigType
from homeassistant.helpers.update_coordinator import DataUpdateCoordinator, UpdateFailed
from homeassistant.util import dt
from pathlib import Path
import voluptuous as vol

from .api import ApiError, Client, DeviceBusy, State, device_url
from .const import CONF_CALIBRATION_TOKEN, DOMAIN, EFFECTS, LEGACY_DISPLAY_NAMES, PROJECT_NAME

_LOGGER = logging.getLogger(__name__)
_PLATFORMS = [Platform.LIGHT, Platform.SENSOR]
CONFIG_SCHEMA = config_entry_only_config_schema(DOMAIN)


class Coordinator(DataUpdateCoordinator[State]):
    def __init__(self, hass: HomeAssistant, entry: ConfigEntry) -> None:
        super().__init__(
            hass,
            _LOGGER,
            config_entry=entry,
            name=DOMAIN,
            update_interval=timedelta(seconds=5),
            always_update=True,
        )
        data = entry.data
        self._client = Client(
            async_get_clientsession(hass),
            device_url(data[CONF_HOST], data[CONF_PORT]),
            data[CONF_TOKEN],
        )
        self._device_id = entry.unique_id
        self._calibration_token = data.get(CONF_CALIBRATION_TOKEN)
        self._io = Lock()
        self.automation_supported = False
        self.last_confirmed: datetime | None = None
        self.device_info = DeviceInfo(
            identifiers={(DOMAIN, self._device_id)},
            name=PROJECT_NAME,
            model="ESP8266",
        )

    async def _async_setup(self) -> None:
        try:
            self.automation_supported = await self._client.check_version()
        except ApiError as err:
            raise UpdateFailed(str(err)) from err

    async def _read(self, patch: dict | None = None) -> State:
        state = await self._client.state(device_id=self._device_id, patch=patch)
        self.last_confirmed = dt.utcnow()
        return state

    async def _async_update_data(self) -> State:
        async with self._io:
            try:
                return await self._read()
            except ApiError as err:
                raise UpdateFailed(str(err)) from err

    async def async_apply(self, patch: dict) -> None:
        async with self._io:
            try:
                state = await self._read(patch)
            except DeviceBusy as err:
                raise HomeAssistantError(str(err)) from err
            except ApiError as err:
                self.async_set_update_error(UpdateFailed(str(err)))
                raise HomeAssistantError(
                    "The controller did not confirm the command"
                ) from err
            self.async_set_updated_data(state)

    async def async_led_count(self) -> int:
        async with self._io:
            return await self._client.led_count()

    async def async_calibration(self, method: str, payload: dict | None) -> dict:
        if not self._calibration_token:
            raise ApiError("Calibration token is missing from the integration configuration")
        async with self._io:
            return await self._client.calibration(
                method, self._device_id, self._calibration_token, payload
            )

    @property
    def effect_ids(self) -> tuple[str, ...]:
        return self._client.effect_ids

    async def async_apply_map(self, payload: dict) -> dict:
        if not self._calibration_token:
            raise ApiError("Calibration token is missing from the integration configuration")
        async with self._io:
            result = await self._client.spatial_map(self._device_id, self._calibration_token, payload)
            self.async_set_updated_data(await self._read())
            return result

    async def async_effects_catalog(self) -> dict:
        async with self._io:
            catalog = await self._client.effects_catalog()
            for item in catalog:
                if item.get("author") in LEGACY_DISPLAY_NAMES:
                    item["author"] = PROJECT_NAME
            # Refresh capabilities after a controller firmware upgrade as well.
            caps = await self._client.capabilities()
            self._client.effect_presets_supported = caps.get("effect_presets") is True
            self._client.preset_transactions = caps.get("preset_transactions") is True
            library = await self._client.effects_library(self._device_id)
            return {"catalog": catalog, "library": library,
                    "effect_presets": self._client.effect_presets_supported}

    async def async_save_effects(self, payload: dict, *, replace: bool = False) -> dict:
        async with self._io:
            if not replace:
                current = await self._client.effects_library(self._device_id)
                changes = 0
                for key in ("palettes", "presets", "favorites"):
                    values = payload[key]
                    if not isinstance(values, list):
                        raise ValueError("Invalid effects library")
                    if key == "favorites":
                        if any(not isinstance(item, str) for item in values):
                            raise ValueError("Invalid favorites")
                        changes += len(set(values) ^ set(current[key]))
                        continue
                    if len(values) != len(current[key]):
                        raise ValueError("Invalid effects library")
                    for old, new in zip(current[key], values, strict=True):
                        if old != new:
                            if new is None:
                                raise PermissionError("Library replacement requires an administrator")
                            changes += 1
                if changes > 1:
                    raise PermissionError("Library replacement requires an administrator")
            result = await self._client.effects_library(self._device_id, payload)
            self.async_set_updated_data(await self._read())
            return result

    async def async_effect_presets(self, effect: str, payload: dict | None = None) -> list:
        async with self._io:
            return await self._client.effect_presets(self._device_id, effect, payload)

    async def async_effects_backup(self, library: dict | None = None) -> dict:
        async with self._io:
            if library is None:
                library = await self._client.effects_library(self._device_id)
            if self._client.effect_presets_supported:
                library = {**library, "effect_presets": {
                    effect: await self._client.effect_presets(self._device_id, effect)
                    for effect in self._client.effect_ids
                }}
            return library

    async def async_validate_preset_backup(self, banks: dict, library: dict) -> None:
        if not self._client.effect_presets_supported:
            raise ValueError("This controller does not support independent effect presets")
        palettes = library["palettes"]
        if not isinstance(palettes, list) or len(palettes) > 4:
            raise ValueError("Invalid effects library")
        mask = 15 | sum(1 << (index + 4) for index, palette in enumerate(palettes) if palette)
        async with self._io:
            for effect, slots in banks.items():
                if not isinstance(slots, list) or len(slots) != 10:
                    raise ValueError("Invalid preset bank")
                await self._client.validate_preset_bank(self._device_id, effect, slots, mask)

    async def async_restore_presets(self, banks: dict) -> dict:
        async with self._io:
            if not self._client.effect_presets_supported:
                raise ValueError("This controller does not support independent effect presets")
            return {
                effect: await self._client.effect_presets(self._device_id, effect, {"slots": slots})
                for effect, slots in banks.items()
            }

    async def async_preview_command(self, method: str, payload: dict | None = None) -> State:
        async with self._io:
            response = await self._client.automation(method, "preview", self._device_id, payload)
            state = self._client.decode_state(response, device_id=self._device_id)
            if state.preview != (method == "POST"):
                raise ApiError("Controller did not confirm preview state")
            if payload is not None:
                if state.effect != payload["effect"]:
                    raise ApiError("Controller did not confirm the requested effect")
                settings = payload.get("settings", {})
                for key in ("speed", "scale", "reverse", "palette"):
                    if key in settings and settings[key] != getattr(state, key):
                        raise ApiError("Controller did not confirm the requested settings")
                if any(state.options.get(key) != value for key, value in settings.get("options", {}).items()):
                    raise ApiError("Controller did not confirm the requested effect options")
            self.last_confirmed = dt.utcnow()
            self.async_set_updated_data(state)
            return state

    async def async_read_automation(self, endpoint: str) -> dict:
        if not self.automation_supported:
            raise HomeAssistantError("Autonomous playback requires firmware 0.2 or later")
        async with self._io:
            return await self._client.automation("GET", endpoint, self._device_id, None)

    async def async_device_details(self) -> dict:
        async with self._io:
            capabilities = await self._client.capabilities()
        fields = ("api_version", "firmware_version", "led_count", "output_limit",
                  "map_dimensions", "ota", "persistence", "setup_ap", "calibration")
        return {field: capabilities[field] for field in fields if field in capabilities}

    async def async_automation(
        self, method: str, endpoint: str, payload: dict | None = None
    ) -> None:
        if not self.automation_supported:
            raise HomeAssistantError("Autonomous playback requires firmware 0.2 or later")
        async with self._io:
            try:
                await self._client.automation(method, endpoint, self._device_id, payload)
                state = await self._read()
            except ApiError as err:
                raise HomeAssistantError(str(err)) from err
            self.async_set_updated_data(state)


type CustomEntry = ConfigEntry[Coordinator]


async def async_setup(hass: HomeAssistant, config: ConfigType) -> bool:
    from .calibration_ws import register_calibration
    from .effects_ws import register_effects
    from .studio_ws import register_studio

    register_calibration(hass)
    register_effects(hass)
    register_studio(hass)
    await hass.http.async_register_static_paths([
        StaticPathConfig("/gyvertwink-custom/calibration", str(Path(__file__).parent / "frontend"), False)
    ])

    def register(name, schema):
        async_register_platform_entity_service(
            hass, DOMAIN, name, entity_domain=Platform.LIGHT,
            schema=schema, func=f"async_{name}",
        )

    register("set_playlists", {vol.Required("playlists"): vol.All([dict], vol.Length(max=4))})
    register("playback", {
        vol.Required("action"): vol.In(("activate", "pause", "resume", "next", "previous")),
        vol.Optional("playlist"): vol.All(int, vol.Range(min=0, max=4)),
    })
    register("preview", {
        vol.Required("action"): vol.In(("start", "cancel", "save")),
        vol.Optional("effect"): vol.In(EFFECTS),
        vol.Optional("seconds"): vol.All(int, vol.Range(min=1, max=120)),
        vol.Optional("settings"): dict,
    })
    register("set_schedule", {
        vol.Required("enabled"): bool,
        vol.Required("timezone"): vol.All(str, vol.Length(min=1, max=63)),
        vol.Required("events"): vol.All([dict], vol.Length(max=14)),
    })
    return True


async def async_setup_entry(hass: HomeAssistant, entry: CustomEntry) -> bool:
    coordinator = Coordinator(hass, entry)
    await coordinator.async_config_entry_first_refresh()
    entry.runtime_data = coordinator
    if entry.title in LEGACY_DISPLAY_NAMES:
        hass.config_entries.async_update_entry(entry, title=PROJECT_NAME)
    await hass.config_entries.async_forward_entry_setups(entry, _PLATFORMS)
    return True


async def async_unload_entry(hass: HomeAssistant, entry: CustomEntry) -> bool:
    return await hass.config_entries.async_unload_platforms(entry, _PLATFORMS)
