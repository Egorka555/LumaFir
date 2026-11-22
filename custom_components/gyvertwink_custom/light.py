"""Light controlled by confirmed responses from the controller."""

from homeassistant.components.light import (
    ATTR_BRIGHTNESS,
    ATTR_EFFECT,
    ColorMode,
    LightEntity,
    LightEntityFeature,
)
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers.entity_platform import AddConfigEntryEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from . import Coordinator, CustomEntry
from .const import EFFECT_DIMENSIONS, EFFECTS

_EFFECT_IDS = {label: key for key, label in EFFECTS.items()}


async def async_setup_entry(
    hass: HomeAssistant,
    entry: CustomEntry,
    async_add_entities: AddConfigEntryEntitiesCallback,
) -> None:
    async_add_entities([CustomLight(entry.runtime_data)])


class CustomLight(CoordinatorEntity[Coordinator], LightEntity):
    _attr_color_mode = ColorMode.BRIGHTNESS
    _attr_supported_color_modes = {ColorMode.BRIGHTNESS}
    _attr_supported_features = LightEntityFeature.EFFECT
    _attr_has_entity_name = True
    _attr_translation_key = "garland"
    _attr_name = None

    def __init__(self, coordinator: Coordinator) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = coordinator.data.device_id
        self._attr_device_info = coordinator.device_info

    @property
    def is_on(self) -> bool:
        return self.coordinator.data.on

    @property
    def brightness(self) -> int:
        return self.coordinator.data.brightness

    @property
    def effect(self) -> str:
        return EFFECTS[self.coordinator.data.effect]

    @property
    def effect_list(self) -> list[str]:
        dimensions = self.coordinator.data.map_dimensions
        return [
            EFFECTS[effect] for effect in self.coordinator.effect_ids
            if EFFECT_DIMENSIONS.get(effect, 0) <= dimensions
        ]

    @property
    def extra_state_attributes(self) -> dict:
        if not self.coordinator.automation_supported:
            return {}
        state = self.coordinator.data
        return {
            "playlist": state.playlist,
            "position": state.position,
            "paused": state.paused,
            "preview": state.preview,
            "speed": state.speed,
            "scale": state.scale,
            "reverse": state.reverse,
            "save_pending": state.save_pending,
            "calibrating": state.calibrating,
            "palette": state.palette,
            "map_dimensions": state.map_dimensions,
            **({"options": state.options} if state.options else {}),
        }

    async def async_set_playlists(self, playlists: list[dict]) -> None:
        await self.coordinator.async_automation("PUT", "playlists", {"playlists": playlists})

    async def async_playback(self, action: str, playlist: int | None = None) -> None:
        payload: dict = {"action": action}
        if playlist is not None:
            payload["playlist"] = playlist
        await self.coordinator.async_automation("POST", "playback", payload)

    async def async_preview(self, action: str, **parameters) -> None:
        if action == "start":
            await self.coordinator.async_automation("POST", "preview", parameters)
        elif parameters:
            raise HomeAssistantError("Only a start action accepts preview parameters")
        else:
            method = "PUT" if action == "save" else "DELETE"
            await self.coordinator.async_automation(method, "preview")

    async def async_set_schedule(
        self, enabled: bool, timezone: str, events: list[dict]
    ) -> None:
        await self.coordinator.async_automation(
            "PUT", "schedule", {"enabled": enabled, "timezone": timezone, "events": events}
        )

    async def async_turn_on(self, **kwargs) -> None:
        patch = {"on": True}
        if ATTR_BRIGHTNESS in kwargs:
            patch["brightness"] = kwargs[ATTR_BRIGHTNESS]
        if ATTR_EFFECT in kwargs:
            effect_id = _EFFECT_IDS.get(kwargs[ATTR_EFFECT])
            if effect_id is None:
                raise HomeAssistantError("Unknown LumaFir effect")
            patch["effect"] = effect_id
        await self.coordinator.async_apply(patch)

    async def async_turn_off(self, **kwargs) -> None:
        await self.coordinator.async_apply({"on": False})
