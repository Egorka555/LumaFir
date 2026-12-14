"""Connect to a LumaFir controller by local address."""

import re

import voluptuous as vol

from homeassistant.config_entries import ConfigFlow, ConfigFlowResult
from homeassistant.const import CONF_HOST, CONF_PORT, CONF_TOKEN
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from homeassistant.helpers.selector import TextSelector, TextSelectorConfig, TextSelectorType

from .api import ApiError, Client, InvalidToken, PairingClosed, device_url, pair
from .const import CONF_CALIBRATION_TOKEN, DOMAIN, PROJECT_NAME

_TOKEN_PATTERN = r"[A-Za-z0-9_-]{32,128}"
_PASSWORD_INPUT = TextSelector(TextSelectorConfig(type=TextSelectorType.PASSWORD))


def _valid_calibration_token(value: str, normal_token: str) -> bool:
    return not value or (value != normal_token and re.fullmatch(_TOKEN_PATTERN, value) is not None)


class CustomConfigFlow(ConfigFlow, domain=DOMAIN):
    VERSION = 1

    async def async_step_user(
        self, user_input: dict | None = None
    ) -> ConfigFlowResult:
        errors = {}
        if user_input is not None:
            host = user_input[CONF_HOST].strip()
            port = user_input[CONF_PORT]
            token = user_input.get(CONF_TOKEN, "").strip()
            calibration_token = user_input.get(CONF_CALIBRATION_TOKEN, "").strip()
            url = ""
            try:
                url = device_url(host, port)
            except ValueError:
                errors[CONF_HOST] = "invalid_host"
            if not token and not errors:
                # No token typed: pair with the controller (firmware 0.7.0+).
                try:
                    token, calibration_token = await pair(async_get_clientsession(self.hass), url)
                except PairingClosed:
                    errors["base"] = "pairing_closed"
                except ApiError:
                    errors["base"] = "cannot_connect"
            if not errors and re.fullmatch(_TOKEN_PATTERN, token) is None:
                errors[CONF_TOKEN] = "invalid_token_format"
            if not errors and not _valid_calibration_token(calibration_token, token):
                errors[CONF_CALIBRATION_TOKEN] = "invalid_calibration_token"
            if not errors:
                client = Client(async_get_clientsession(self.hass), url, token)
                try:
                    await client.check_version()
                    state = await client.state()
                except InvalidToken:
                    errors[CONF_TOKEN] = "invalid_auth"
                except ApiError:
                    errors["base"] = "cannot_connect"
                else:
                    await self.async_set_unique_id(state.device_id)
                    self._abort_if_unique_id_configured()
                    return self.async_create_entry(
                        title=PROJECT_NAME,
                        data={CONF_HOST: host, CONF_PORT: port, CONF_TOKEN: token,
                              CONF_CALIBRATION_TOKEN: calibration_token},
                    )

        return self.async_show_form(
            step_id="user",
            data_schema=vol.Schema(
                {
                    vol.Required(CONF_HOST): str,
                    vol.Required(CONF_PORT, default=80): vol.All(
                        vol.Coerce(int), vol.Range(min=1, max=65535)
                    ),
                    vol.Optional(CONF_TOKEN): _PASSWORD_INPUT,
                    vol.Optional(CONF_CALIBRATION_TOKEN): _PASSWORD_INPUT,
                }
            ),
            errors=errors,
        )

    async def async_step_reconfigure(self, user_input: dict | None = None) -> ConfigFlowResult:
        entry = self._get_reconfigure_entry()
        errors = {}
        if user_input is not None:
            token = user_input.get(CONF_CALIBRATION_TOKEN, "").strip()
            if _valid_calibration_token(token, entry.data[CONF_TOKEN]):
                return self.async_update_reload_and_abort(
                    entry, data_updates={CONF_CALIBRATION_TOKEN: token}
                )
            errors[CONF_CALIBRATION_TOKEN] = "invalid_calibration_token"
        return self.async_show_form(
            step_id="reconfigure",
            data_schema=vol.Schema({vol.Required(CONF_CALIBRATION_TOKEN): _PASSWORD_INPUT}),
            errors=errors,
        )
