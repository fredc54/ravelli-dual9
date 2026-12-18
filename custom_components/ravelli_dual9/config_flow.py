"""Configuration guidée : détection du module par MQTT (aucun mot de passe, aucune adresse IP à saisir)."""
from __future__ import annotations

import asyncio
from typing import Any

import voluptuous as vol

from homeassistant.components import mqtt
from homeassistant.config_entries import ConfigFlow, ConfigFlowResult
from homeassistant.core import callback
from homeassistant.helpers.service_info.mqtt import MqttServiceInfo

from .const import CONF_BASE_TOPIC, DEFAULT_BASE_TOPIC, DELAI_DETECTION_S, DOMAIN

TITRE = "Poêle Ravelli Dual 9"


class RavelliDual9ConfigFlow(ConfigFlow, domain=DOMAIN):
    """Un seul module par installation."""

    VERSION = 1

    def __init__(self) -> None:
        self._base_topic = DEFAULT_BASE_TOPIC

    async def _module_en_ligne(self, base_topic: str) -> bool:
        """Vrai si le module publie « online » sur <base>/status (message retenu : réponse immédiate)."""
        trouve = asyncio.Event()

        @callback
        def _recu(message: Any) -> None:
            if message.payload == "online":
                trouve.set()

        desabonner = await mqtt.async_subscribe(self.hass, f"{base_topic}/status", _recu)
        try:
            async with asyncio.timeout(DELAI_DETECTION_S):
                await trouve.wait()
            return True
        except TimeoutError:
            return False
        finally:
            desabonner()

    async def async_step_user(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        """Ajout manuel : le sujet de base est proposé par défaut."""
        await self.async_set_unique_id(DOMAIN)
        self._abort_if_unique_id_configured()
        if not await mqtt.async_wait_for_mqtt_client(self.hass):
            return self.async_abort(reason="mqtt_indisponible")

        erreurs: dict[str, str] = {}
        if user_input is not None:
            base = user_input[CONF_BASE_TOPIC].strip().strip("/")
            if base and await self._module_en_ligne(base):
                return self.async_create_entry(title=TITRE, data={CONF_BASE_TOPIC: base})
            erreurs["base"] = "module_introuvable"

        schema = vol.Schema({vol.Required(CONF_BASE_TOPIC, default=self._base_topic): str})
        return self.async_show_form(step_id="user", data_schema=schema, errors=erreurs)

    async def async_step_mqtt(self, discovery_info: MqttServiceInfo) -> ConfigFlowResult:
        """Détection automatique : le module vient de publier son état sur MQTT."""
        await self.async_set_unique_id(DOMAIN)
        self._abort_if_unique_id_configured()
        if discovery_info.payload != "online":
            return self.async_abort(reason="module_hors_ligne")
        self._base_topic = discovery_info.topic.removesuffix("/status")
        return await self.async_step_confirm()

    async def async_step_confirm(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        """Confirmation d'un module détecté."""
        if user_input is not None:
            return self.async_create_entry(title=TITRE, data={CONF_BASE_TOPIC: self._base_topic})
        self._set_confirm_only()
        return self.async_show_form(
            step_id="confirm", description_placeholders={"base_topic": self._base_topic}
        )
