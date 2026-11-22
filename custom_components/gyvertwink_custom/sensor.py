"""Expose the last confirmed snapshot during controller outages."""

from datetime import datetime

from homeassistant.components.sensor import SensorDeviceClass, SensorEntity
from homeassistant.const import EntityCategory
from homeassistant.core import HomeAssistant
from homeassistant.helpers.entity_platform import AddConfigEntryEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from . import Coordinator, CustomEntry
from .const import EFFECTS


async def async_setup_entry(
    hass: HomeAssistant,
    entry: CustomEntry,
    async_add_entities: AddConfigEntryEntitiesCallback,
) -> None:
    async_add_entities([LastConfirmed(entry.runtime_data)])


class LastConfirmed(CoordinatorEntity[Coordinator], SensorEntity):
    _attr_device_class = SensorDeviceClass.TIMESTAMP
    _attr_entity_category = EntityCategory.DIAGNOSTIC
    _attr_has_entity_name = True
    _attr_translation_key = "last_confirmed"

    def __init__(self, coordinator: Coordinator) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = f"{coordinator.data.device_id}-last-confirmed"
        self._attr_device_info = coordinator.device_info

    @property
    def available(self) -> bool:
        return self.coordinator.last_confirmed is not None

    @property
    def native_value(self) -> datetime | None:
        return self.coordinator.last_confirmed

    @property
    def extra_state_attributes(self) -> dict:
        state = self.coordinator.data
        return {
            "last_confirmed_on": state.on,
            "last_confirmed_brightness": state.brightness,
            "last_confirmed_effect": EFFECTS[state.effect],
        }
