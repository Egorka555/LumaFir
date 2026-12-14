"""Exercise the real HA Core integration with a loopback v1 controller."""

import asyncio
import json
import secrets
import shutil
import socket
from pathlib import Path
from tempfile import TemporaryDirectory

from aiohttp import ClientSession, web
from itertools import count
from homeassistant import auth, loader
from homeassistant.auth.const import GROUP_ID_ADMIN, GROUP_ID_USER
from homeassistant.bootstrap import async_load_base_functionality
from homeassistant.config_entries import SOURCE_USER, ConfigEntries
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry, entity_registry, translation
from homeassistant.setup import async_setup_component
from yaml import safe_load

ROOT = Path(__file__).resolve().parents[1]
DOMAIN = "gyvertwink_custom"
ENTITY = "light.gyvertwink_custom_mvp"
LAST_CONFIRMED = "sensor.gyvertwink_custom_mvp_last_confirmed"


async def smoke(config_dir: str) -> None:
    shutil.copytree(ROOT / "custom_components", Path(config_dir) / "custom_components")
    token = secrets.token_urlsafe()
    calibration_token = secrets.token_urlsafe()
    state = {"device_id": "esp8266-abc123", "on": False, "brightness": 128, "effect": "solid"}
    online = True
    acknowledge = True
    writes = 0
    configured_playlists = []
    configured_schedule = None
    calibration_index = None
    advanced = False
    preview_base = {}
    preset_banks = {}
    transfers = {}
    transfer_ids = count(1)
    library = {"palettes": [None] * 4, "presets": [None] * 6, "favorites": []}
    pairing_open = False

    async def api(request: web.Request) -> web.Response:
        nonlocal writes, configured_playlists, configured_schedule, calibration_index, library, preview_base
        endpoint = request.match_info["endpoint"]
        if endpoint == "pair" and request.method == "POST":
            if not pairing_open:
                return web.json_response({"error": "pairing_closed"}, status=403)
            return web.json_response({"device_id": state["device_id"], "api_token": token,
                                      "technical_token": calibration_token})
        access = calibration_token if endpoint in ("calibration", "spatial-map") else token
        if request.headers.get("Authorization") != f"Bearer {access}":
            raise web.HTTPUnauthorized()
        if not online:
            raise web.HTTPServiceUnavailable()
        match endpoint:
            case "capabilities":
                return web.json_response({
                    "api_version": 1, "playlists": True, "preview": True, "led_count": 3,
                    "firmware_version": "0.5.3" if advanced else "0.4.0", "effect_presets": advanced,
                    "preset_transactions": advanced, "ota": False, "private_test_field": "excluded",
                })
            case "effects":
                if not advanced:
                    return web.json_response({"effects": ["solid", "rainbow"]})
                ids = ["solid", "rainbow", "gradient", "noise", "depth_wave", "twinkle", "ring", "paint", "snowfall", "fire", "spiral", "snake"]
                spatial = {"depth_wave", "ring", "paint", "snowfall", "fire", "spiral"}
                return web.json_response({
                    "effects": ids,
                    "catalog": [{"id": effect, "ready": effect not in spatial or state.get("map_dimensions") == 3}
                                for effect in ids],
                })
            case "effects-library":
                if request.method == "PUT":
                    if request.headers.get("X-GT-Device") != state["device_id"]:
                        raise web.HTTPPreconditionFailed()
                    library = await request.json()
                return web.json_response(library)
            case "effect-presets":
                effect = request.query["effect"]
                slots = preset_banks.setdefault(effect, [None] * 10)
                if request.method == "PUT":
                    if request.headers.get("X-GT-Device") != state["device_id"]:
                        raise web.HTTPPreconditionFailed()
                    data = await request.json()
                    if "validate_palettes" in data:
                        if any(slot and slot["settings"].get("speed", 0) > 100 for slot in (data["slots"] if "slots" in data else [data["validate_slot"]])):
                            raise web.HTTPBadRequest()
                        return web.json_response({"valid": True})
                    operation = data.get("operation")
                    if operation == "begin":
                        transaction = next(transfer_ids)
                        transfers[transaction] = (effect, json.loads(json.dumps(slots)), [None] * 10)
                        return web.json_response({"transaction": transaction})
                    if operation in ("stage", "commit"):
                        active_effect, original, staged = transfers[data["transaction"]]
                        assert active_effect == effect
                        if operation == "stage":
                            staged[data["slot"]] = data["preset"]
                            return web.json_response({"valid": True})
                        assert slots == original
                        slots[:] = staged
                        del transfers[data["transaction"]]
                    elif "slots" in data:
                        slots[:] = data["slots"]
                    else:
                        i = data["slot"]
                        if slots[i] != data["expected"]:
                            return web.json_response({"error": "preset_changed"}, status=409)
                        if data["operation"] == "save":
                            slots[i] = data["preset"]
                        elif data["operation"] == "rename":
                            slots[i]["name"] = data["name"]
                        else:
                            slots[i] = None
                return web.json_response({"slots": slots})
            case "spatial-map":
                if request.method != "PUT" or request.headers.get("X-GT-Device") != state["device_id"]:
                    raise web.HTTPPreconditionFailed()
                model = await request.json()
                assert model["dimensions"] == 2 and len(bytes.fromhex(model["points"])) == 6
                state["map_dimensions"] = model["dimensions"]
                return web.json_response({"dimensions": 2, "led_count": 3})
            case "state":
                if request.method == "PATCH":
                    if request.headers.get("X-GT-Device") != state["device_id"]:
                        raise web.HTTPPreconditionFailed()
                    writes += 1
                    if acknowledge:
                        state.update(await request.json())
                return web.json_response(state)
            case "calibration":
                if request.headers.get("X-GT-Device") != state["device_id"]:
                    raise web.HTTPPreconditionFailed()
                if request.method == "POST":
                    calibration_index = -1
                    return web.json_response({"session": 723, "led_count": 3})
                data = await request.json()
                if data["session"] != 723:
                    raise web.HTTPConflict()
                if request.method == "PUT":
                    calibration_index = data["index"]
                    return web.json_response({"index": calibration_index})
                calibration_index = None
                return web.json_response({"restored": True})
            case "playlists" | "playback" | "preview" | "schedule":
                if request.headers.get("X-GT-Device") != state["device_id"]:
                    raise web.HTTPPreconditionFailed()
                if request.method == "GET":
                    if endpoint == "playlists":
                        return web.json_response({"playlists": configured_playlists})
                    return web.json_response(configured_schedule)
                if endpoint == "playlists":
                    configured_playlists = (await request.json())["playlists"]
                elif endpoint == "playback":
                    data = await request.json()
                    if data["action"] == "activate":
                        state.update(playlist=data["playlist"], position=1, paused=False)
                    else:
                        state["paused"] = data["action"] == "pause"
                elif endpoint == "preview":
                    if request.method == "POST":
                        payload = await request.json()
                        if "settings" in payload:
                            if not state.get("preview"):
                                preview_base = dict(state)
                            state.update(effect=payload["effect"], **payload["settings"])
                    elif preview_base:
                        state.clear()
                        state.update(preview_base)
                        preview_base = {}
                    state["preview"] = request.method == "POST"
                elif endpoint == "schedule":
                    configured_schedule = await request.json()
                return web.json_response(state)
            case _:
                raise web.HTTPNotFound()

    app = web.Application()
    app.router.add_route("*", "/api/v1/{endpoint}", api)
    runner = web.AppRunner(app)
    await runner.setup()
    await web.TCPSite(runner, "127.0.0.1", 0).start()
    port = runner.addresses[0][1]
    hass = HomeAssistant(config_dir)
    loader.async_setup(hass)
    with socket.socket() as bind:
        bind.bind(("127.0.0.1", 0))
        ha_port = bind.getsockname()[1]
    config = {"http": {"server_host": ["127.0.0.1"], "server_port": ha_port}}
    hass.config_entries = ConfigEntries(hass, config)

    try:
        await loader.async_get_custom_components(hass)
        assert await async_load_base_functionality(hass)
        hass.auth = await auth.auth_manager_from_config(hass, [], [])
        for component in ("homeassistant", "persistent_notification", "network", "light", "websocket_api"):
            assert await async_setup_component(hass, component, config)
        await hass.async_start()
        form = await hass.config_entries.flow.async_init(
            DOMAIN, context={"source": SOURCE_USER}
        )
        login = {"host": "127.0.0.1", "port": port, "token": "x" * 32}
        wrong = await hass.config_entries.flow.async_configure(form["flow_id"], login)
        assert wrong["errors"] == {"token": "invalid_auth"}
        valid = await hass.config_entries.flow.async_configure(
            form["flow_id"], {**login, "token": token, "calibration_token": calibration_token}
        )
        assert valid["type"] == "create_entry"
        await hass.async_block_till_done()
        entry = valid["result"]
        assert entry.title == "LumaFir"
        # Pairing without typed tokens (firmware 0.7.0): refused while closed,
        # and the paired tokens reach the same controller when open.
        pair_form = await hass.config_entries.flow.async_init(DOMAIN, context={"source": SOURCE_USER})
        address = {"host": "127.0.0.1", "port": port}
        closed = await hass.config_entries.flow.async_configure(pair_form["flow_id"], address)
        assert closed["errors"] == {"base": "pairing_closed"}
        pairing_open = True
        paired = await hass.config_entries.flow.async_configure(pair_form["flow_id"], address)
        assert paired["type"] == "abort" and paired["reason"] == "already_configured"
        pairing_open = False
        entities = entity_registry.async_get(hass)
        actual = entities.async_get_entity_id("light", DOMAIN, state["device_id"])
        diagnostic = entities.async_get_entity_id("sensor", DOMAIN, state["device_id"] + "-last-confirmed")
        light_registry = entities.async_get(actual)
        devices = device_registry.async_get(hass)
        device_id = light_registry.device_id
        assert devices.async_get(device_id).name == "LumaFir"
        # Recreate the names and IDs of an installation from before the rebrand.
        assert await hass.config_entries.async_unload(entry.entry_id)
        entities.async_update_entity(actual, new_entity_id=ENTITY, translation_key=None)
        entities.async_update_entity(diagnostic, new_entity_id=LAST_CONFIRMED)
        old_title = "GyverTwink Custom MVP"
        hass.config_entries.async_update_entry(entry, title=old_title)
        devices.async_update_device(device_id, name=old_title)
        assert await hass.config_entries.async_setup(entry.entry_id)
        await hass.async_block_till_done()
        assert entry.title == devices.async_get(device_id).name == "LumaFir"
        restored = entities.async_get(ENTITY)
        assert restored.unique_id == light_registry.unique_id and restored.device_id == device_id
        coord = entry.runtime_data
        assert hass.states.get(ENTITY).state == "off"
        print("PASS: authenticated config flow and initial state")

        async def service(action: str, **data) -> None:
            await hass.services.async_call(
                "light", action, {"entity_id": ENTITY, **data}, blocking=True
            )

        await service("turn_on", brightness=99, effect="Rainbow")
        assert state["on"] is True and state["brightness"] == 99 and state["effect"] == "rainbow"
        current = hass.states.get(ENTITY)
        assert current.state == "on"
        assert current.attributes["brightness"] == 99
        assert current.attributes["effect"] == "Rainbow"
        assert current.attributes["effect_list"] == ["Solid", "Rainbow"]
        registry = entity_registry.async_get(hass).async_get(ENTITY)
        assert registry.translation_key == "garland"
        from custom_components.gyvertwink_custom.const import EFFECTS
        for language, label in (("ru", "\u041e\u0433\u043e\u043d\u044c"), ("lt", "Ugnis"), ("en", "Fire")):
            labels = await translation.async_get_translations(hass, language, "entity", [DOMAIN])
            assert labels[f"component.{DOMAIN}.entity.light.garland.state_attributes.effect.state.Fire"] == label
            assert labels[f"component.{DOMAIN}.entity.sensor.last_confirmed.state_attributes.last_confirmed_effect.state.Fire"] == label
            locale = json.loads((ROOT / "custom_components" / DOMAIN / "frontend" / "locales" / f"{language}.json").read_text(encoding="utf-8"))
            for effect_id, effect_name in EFFECTS.items():
                expected = locale[f"effect.{effect_id}"]
                assert labels[f"component.{DOMAIN}.entity.light.garland.state_attributes.effect.state.{effect_name}"] == expected
        await service("turn_on", effect="Solid")
        assert state["effect"] == "solid"
        await service("turn_off")
        assert state["on"] is False and hass.states.get(ENTITY).state == "off"
        print("PASS: light services, both effects, brightness and confirmed state")

        async def control(service_name: str, **data) -> None:
            await hass.services.async_call(
                DOMAIN, service_name, {"entity_id": ENTITY, **data}, blocking=True
            )

        playlist = [{"cues": [{"effect": "solid"}, {"effect": "rainbow"}]}]
        await control("set_playlists", playlists=playlist)
        assert configured_playlists == playlist
        await control("playback", action="activate", playlist=1)
        await control("playback", action="pause")
        assert coord.data.playlist == 1 and coord.data.paused
        await control("preview", action="start", effect="rainbow", seconds=5)
        assert coord.data.preview
        await control("preview", action="cancel")
        assert not coord.data.preview
        schedule = {"enabled": True, "timezone": "UTC0", "events": [{"days": 31, "minute": 420, "on": True}]}
        await control("set_schedule", **schedule)
        assert configured_schedule == schedule
        print("PASS: HA routes playlists, pause, preview and weekly schedule to the intended controller")

        base_url = f"http://127.0.0.1:{ha_port}"
        admin = await hass.auth.async_create_user("Calibration admin", group_ids=[GROUP_ID_ADMIN])
        member = await hass.auth.async_create_user("Standard test user", group_ids=[GROUP_ID_USER])
        async with ClientSession() as http:
            ids = count(1)
            async with http.get(f"{base_url}/gyvertwink-custom/calibration/card.mjs") as card:
                assert card.status == 200 and "getUserMedia" in await card.text()
            async with http.get(f"{base_url}/gyvertwink-custom/calibration/studio.mjs") as card:
                assert card.status == 200 and "gyvertwink-studio" in await card.text()
            keysets = []
            for language in ("en", "lt", "ru"):
                async with http.get(f"{base_url}/gyvertwink-custom/calibration/locales/{language}.json") as locale:
                    keysets.append((await locale.json()).keys())
            assert keysets[0] == keysets[1] == keysets[2]

            async def authenticate(ws, user) -> None:
                assert (await ws.receive_json())["type"] == "auth_required"
                refresh = await hass.auth.async_create_refresh_token(user, client_id=base_url)
                await ws.send_json({"type": "auth", "access_token": hass.auth.async_create_access_token(refresh)})
                assert (await ws.receive_json())["type"] == "auth_ok"

            async def command(ws, endpoint, operation, **data):
                await ws.send_json({
                    "id": next(ids), "type": f"{DOMAIN}/{endpoint}", "entity_id": ENTITY,
                    "operation": operation, **data,
                })
                return await ws.receive_json()

            async def calibrate(ws, operation, **data):
                return await command(ws, "calibration", operation, **data)

            async def studio(ws, operation, **data):
                return await command(ws, "studio", operation, **data)

            async with http.ws_connect(f"{base_url}/api/websocket") as ws:
                await authenticate(ws, member)
                denied = await calibrate(ws, "begin")
                assert not denied["success"] and denied["error"]["code"] == "unauthorized"
                assert calibration_index is None
                denied = await studio(ws, "device")
                assert not denied["success"] and denied["error"]["code"] == "unauthorized"
                assert (await studio(ws, "playlists"))["result"]["playlists"] == playlist
                assert (await studio(ws, "schedule"))["result"] == schedule
                changed = (await studio(ws, "light", patch={"on": False, "brightness": 103}))["result"]
                assert changed["connected"] and changed["state"]["brightness"] == 103 and not changed["state"]["on"]
                denied = await studio(ws, "light", patch={"output_limit": 128})
                assert not denied["success"]
                marked = {**library, "favorites": ["solid"]}
                assert (await command(ws, "effects", "save", data=marked))["result"] == marked
                replaced = {**marked, "favorites": ["rainbow"]}
                for operation in ("restore", "save"):
                    denied = await command(ws, "effects", operation, data=replaced)
                    assert not denied["success"] and denied["error"]["code"] == "unauthorized"
                assert library == marked
            async with http.ws_connect(f"{base_url}/api/websocket") as ws:
                await authenticate(ws, admin)
                details = (await studio(ws, "device"))["result"]
                assert details["firmware_version"] == "0.4.0" and not details["ota"]
                assert "private_test_field" not in details
                assert (await calibrate(ws, "begin"))["result"]["session"] == 723
                await calibrate(ws, "led", session=723, index=2)
                assert calibration_index == 2
                await calibrate(ws, "finish", session=723)
                assert calibration_index is None
                original = {
                    "format": "gyvertwink-stock-v1.2-eeprom", "flash_sha256": "a" * 64,
                    "led_count": 3, "points": [[1, 7], [2, 8], [4, 9]],
                    "bounds": {"min_x": 1, "min_y": 7, "max_x": 4, "max_y": 9},
                }
                assert (await calibrate(ws, "import", data=original))["success"]
                assert not (await calibrate(ws, "import", data={**original, "flash_sha256": "b" * 64}))["success"]
                capture = {
                    "led_count": 3, "camera": {"width": 1280, "height": 720},
                    "points": [
                        {"x": .1, "y": .5, "confidence": .9}, None,
                        {"x": .7, "y": .3, "confidence": .8},
                    ],
                }
                bundle = (await calibrate(ws, "capture", view="2d", data=capture))["result"]
                assert bundle["original"] == original
                assert (bundle["map_2d"]["measured"], bundle["map_2d"]["estimated"]) == (2, 1)
                assert (await calibrate(ws, "get"))["result"] == bundle
                assert (await calibrate(ws, "import", data=bundle))["result"] == bundle
                applied = await calibrate(ws, "apply_map", map_kind="2d")
                assert applied["success"] and applied["result"]["dimensions"] == 2
                advanced = True

                async def effect_operation(operation, **kwargs):
                    return await command(ws, "effects", operation, **kwargs)

                installed = (await effect_operation("get"))["result"]
                assert len(installed["catalog"]) == 12
                for spatial_id in ("depth_wave", "ring", "paint", "snowfall", "fire"):
                    assert not next(row for row in installed["catalog"] if row["id"] == spatial_id)["ready"]
                marked = {**installed["library"], "favorites": ["twinkle", "snowfall"]}
                assert (await effect_operation("restore", data=marked))["result"] == marked
                backup = (await effect_operation("backup"))["result"]["library"]
                assert {key: backup[key] for key in marked} == marked
                assert len(backup["effect_presets"]) == 12
                assert all(slots == [None] * 10 for slots in backup["effect_presets"].values())
                assert installed["effect_presets"]
                def stored(name, rgb):
                    return {"name": name, "settings": {"palette": 0, "speed": 80,
                        "options": {"accumulated": rgb, "falling": 0xFFFFFF}}}
                snow = {"effect": "snowfall", "slot": 9, "expected": None}
                new = stored("new", 0xFF0000)
                response = await effect_operation("preset_save", data={**snow, "preset": new})
                assert response["result"][9] == new
                assert not (await effect_operation("preset_save", data={**snow, "preset": new}))["success"]
                response = await effect_operation("preset_rename", data={**snow, "expected": new, "name": "renamed"})
                renamed = stored("renamed", 0xFF0000)
                assert response["result"][9] == renamed
                assert (await effect_operation("preset_list", data={"effect": "ring"}))["result"] == [None] * 10
                backup = (await effect_operation("backup"))["result"]["library"]
                assert backup["effect_presets"]["snowfall"][9] == renamed
                response = await effect_operation("preset_delete", data={**snow, "expected": renamed})
                assert response["result"][9] is None
                assert (await effect_operation("restore", data=backup))["success"]
                assert (await effect_operation("preset_list", data={"effect": "snowfall"}))["result"][9] == renamed
                invalid = {**backup, "effect_presets": {"snowfall": [None] * 9 + [{
                    **renamed, "settings": {"palette": 0, "speed": 101},
                }]}}
                assert not (await effect_operation("restore", data=invalid))["success"]
                assert (await effect_operation("preset_list", data={"effect": "snowfall"}))["result"][9] == renamed
                await service("turn_on", effect="Diagonal gradient")
                assert hass.states.get(ENTITY).attributes["effect"] == "Diagonal gradient"
                confirmed = (await studio(ws, "status"))["result"]
                assert confirmed["connected"] and confirmed["state"]["map_dimensions"] == 2
                assert "gradient" in confirmed["effects"] and "depth_wave" not in confirmed["effects"]
                online = False
                await coord.async_refresh()
                offline = (await studio(ws, "status"))["result"]
                assert not offline["connected"] and offline["state"] == confirmed["state"]
                assert offline["confirmed_at"] == confirmed["confirmed_at"]
                online = True
                await coord.async_refresh()
                state["map_dimensions"] = 3
                await coord.async_refresh()
                assert set(("Ring", "Paint", "Snowfall", "Fire", "3D Spiral", "Snake")) <= set(hass.states.get(ENTITY).attributes["effect_list"])
                for effect, options in (
                    ("ring", {"count": 3, "background": 0xFF0000, "ring": 0xFFFFFF}),
                    ("paint", {"colors": [0xFF0000, 0x00FF00, 0x0000FF], "holdSeconds": 60}),
                    ("snowfall", {"run": 2, "intensity": 100, "sway": True}),
                    ("fire", {"height": 60, "intensity": 75, "flicker": 17, "sparks": 0}),
                ):
                    preview = await effect_operation("preview", data={
                        "effect": effect, "settings": {"speed": 40, "options": options},
                    })
                    assert preview["result"]["preview"] and preview["result"]["options"] == options
                    assert (await studio(ws, "status"))["result"]["state"]["options"] == options
                    second = {
                        "ring": {"count": 2, "background": 0x0000FF, "ring": 0x00FF00, "softEdge": True},
                        "paint": {"colors": [255, 16777215], "contrast": 75, "colorMode": 2},
                        "snowfall": {"run": 1, "intensity": 35, "falling": 255, "accumulated": 16711680},
                        "fire": {"height": 90, "intensity": 35, "flicker": 0, "sparks": 10},
                    }[effect]
                    scale = second["sparks"] + 1 if effect == "fire" else 25
                    repeated = await effect_operation("preview", data={
                        "effect": effect, "settings": {"speed": 90, "scale": scale, "options": second},
                    })
                    assert repeated["result"]["preview"] and repeated["result"]["options"] == second
                    assert repeated["result"]["speed"] == 90 and repeated["result"]["scale"] == scale
                    restored = (await effect_operation("cancel"))["result"]
                    assert not restored["preview"] and restored["effect"] == "gradient"
                for effect in ("snake", "spiral"):
                    for mode in range(4):
                        for finish in (range(5) if effect == "spiral" and mode == 3 else (0,)):
                            options = {"mode": mode, "finish": finish, "holdSeconds": 0, "travelSpeed": 40} if effect == "spiral" else {
                                "speed": 395, "length": 17, "secondEnabled": True, "interaction": mode, "boomSparks": 40}
                            response = await effect_operation("preview", data={"effect": effect, "settings": {"options": options}})
                            assert response["result"]["preview"] and response["result"]["options"] == options
                            assert (await effect_operation("cancel"))["result"]["effect"] == "gradient"
                    preset = {"name": effect, "settings": {"speed": 50, "palette": 0, "options": options}}
                    bank = await effect_operation("preset_save", data={"effect": effect, "slot": 9, "expected": None, "preset": preset})
                    assert bank["result"][9] == preset
                    assert (await effect_operation("backup"))["result"]["library"]["effect_presets"][effect][9] == preset
                playlist = [{"cues": [{"effect": "snake"}, {"effect": "spiral"}]}]
                await control("set_playlists", playlists=playlist)
                assert configured_playlists == playlist
                fire = {"name": "Warm", "settings": {"speed": 20, "palette": 3, "scale": 7,
                        "options": {"height": 65, "intensity": 100, "flicker": 32, "sparks": 6}}}
                bank = await effect_operation("preset_save", data={
                    "effect": "fire", "slot": 9, "expected": None, "preset": fire,
                })
                assert len(bank["result"]) == 10 and bank["result"][9] == fire
                assert (await effect_operation("backup"))["result"]["library"]["effect_presets"]["fire"][9] == fire
                playlist = [{"cues": [{"effect": "fire"}, {"effect": "rainbow"}]}]
                await control("set_playlists", playlists=playlist)
                assert configured_playlists == playlist
        print("PASS: real HA WebSocket admin gate, calibration token, original import and separate 2D map")
        print("PASS: studio locales, ordinary control, admin-only technical details and offline snapshot")

        state.update(on=True, brightness=170, effect="rainbow")
        await coord.async_refresh()
        assert hass.states.get(ENTITY).attributes["brightness"] == 170
        confirmed_at = hass.states.get(LAST_CONFIRMED)
        assert confirmed_at.attributes["last_confirmed_brightness"] == 170
        online = False
        await coord.async_refresh()
        unavailable = hass.states.get(ENTITY)
        assert unavailable.state == "unavailable"
        snapshot = hass.states.get(LAST_CONFIRMED)
        assert snapshot.state == confirmed_at.state
        assert snapshot.attributes["last_confirmed_brightness"] == 170
        assert snapshot.attributes["last_confirmed_effect"] == "Rainbow"
        online = True
        await coord.async_refresh()
        assert hass.states.get(ENTITY).state == "on"
        print("PASS: external change, outage, retained confirmed values and recovery")

        acknowledge = False
        try:
            await service("turn_off")
        except HomeAssistantError:
            pass
        else:
            raise AssertionError("Unconfirmed command was reported as success")
        assert hass.states.get(ENTITY).state == "unavailable"
        assert state["on"] is True
        acknowledge = True
        await coord.async_refresh()
        assert hass.states.get(ENTITY).state == "on"
        previous_writes = writes
        state["device_id"] = "esp8266-fedcba"
        try:
            await service("turn_off")
        except HomeAssistantError:
            pass
        else:
            raise AssertionError("Unexpected controller received a write")
        assert writes == previous_writes and state["on"] is True
        print("PASS: unconfirmed command and replaced controller cannot change HA state")

        card = safe_load((ROOT / "ui" / "mvp-card.yaml").read_text(encoding="utf-8"))
        light_card, snapshot_card = card["cards"]
        assert light_card["entity"] == ENTITY
        assert light_card["features"][0]["type"] == "light-brightness"
        assert snapshot_card["entity"] == LAST_CONFIRMED
        assert all(key in snapshot.attributes for key in snapshot_card["state_content"][1:])
        print("PASS: dashboard YAML refers to the actual entity and state attributes")

        assert await hass.config_entries.async_unload(entry.entry_id)
        assert hass.states.get(ENTITY).state == "unavailable"
        print("PASS: integration unload")
    finally:
        try:
            await hass.async_stop(force=True)
        finally:
            await runner.cleanup()


if __name__ == "__main__":
    with TemporaryDirectory(prefix="gyvertwink-ha-") as path:
        asyncio.run(smoke(path))
